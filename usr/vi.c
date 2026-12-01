#include <string.h>
#include <unix.h>

struct editor {
    char text[FILE_BYTES], path[PATH_BYTES];
    struct tty_size size;
    const char *message;
    int length, cursor, top, left, goal;
    bool insert, dirty, final_newline;
};

static int line_start(const struct editor *edit, int pos)
{
    while (pos > 0 && edit->text[pos - 1] != '\n')
        pos--;
    return pos;
}

static int line_end(const struct editor *edit, int pos)
{
    while (pos < edit->length && edit->text[pos] != '\n')
        pos++;
    return pos;
}

static int cell_width(char c, int column)
{
    return c == '\t' ? 8 - column % 8 : 1;
}

static char printable(u8 c)
{
    return c >= ' ' && c <= '~' ? c : '?';
}

static int column_at(const struct editor *edit, int start, int pos)
{
    int column = 0;
    for (int i = start; i < pos; i++)
        column += cell_width(edit->text[i], column);
    return column;
}

static void move_cursor(int row, int col)
{
    struct tty_cursor cursor = { row, col };
    ioctl(1, TTY_MOVE, &cursor);
}

static void status_line(const struct editor *edit, const char *prefix,
                        const char *text, const char *suffix)
{
    const char *parts[] = { prefix, text, suffix };
    char cells[TTY_COLS];
    int n = 0;
    for (int i = 0; i < 3; i++)
        for (const char *s = parts[i]; *s && n < edit->size.cols - 1; s++)
            cells[n++] = printable(*s);
    move_cursor(edit->size.rows - 1, 0);
    write(1, cells, n);
    ioctl(1, TTY_ERASE, 0);
}

static void redraw(struct editor *edit)
{
    int start = line_start(edit, edit->cursor);
    int height = edit->size.rows - 1, width = edit->size.cols;
    int row = 0, col = column_at(edit, start, edit->cursor);
    if (edit->top > start)
        edit->top = start;
    for (int i = edit->top; i < start; i++)
        if (edit->text[i] == '\n')
            row++;
    while (row >= height) {
        edit->top = line_end(edit, edit->top) + 1;
        row--;
    }
    if (edit->left > col)
        edit->left = col;
    else if (col >= edit->left + width)
        edit->left = col - width + 1;

    char cells[TTY_COLS];
    int at = edit->top, right = edit->left + width;
    for (int y = 0; y < height; y++) {
        int n = 0;
        if (at > edit->length) {
            cells[n++] = '~';
        } else {
            int end = line_end(edit, at), x = 0;
            for (; at < end && x < right; at++) {
                char c = edit->text[at];
                int next = x + cell_width(c, x);
                for (; x < next && x < right; x++)
                    if (x >= edit->left)
                        cells[n++] = c == '\t' ? ' ' : printable(c);
            }
            at = end + 1;
        }
        move_cursor(y, 0);
        write(1, cells, n);
        if (n < width)
            ioctl(1, TTY_ERASE, 0);
    }

    if (edit->message)
        status_line(edit, "", edit->message, "");
    else
        status_line(edit, edit->insert ? "-- INSERT -- " : "",
                    *edit->path ? edit->path : "[No Name]", edit->dirty ? " [+]" : "");
    move_cursor(row, col - edit->left);
}

static bool insert_byte(struct editor *edit, int at, char c)
{
    bool final_newline = edit->final_newline || !edit->length;
    if (edit->length + 1 + final_newline > FILE_BYTES) {
        edit->message = "File is full";
        return false;
    }
    memmove(edit->text + at + 1, edit->text + at, edit->length - at);
    edit->text[at] = c;
    edit->length++;
    edit->final_newline = final_newline;
    edit->dirty = true;
    return true;
}

static void erase_bytes(struct editor *edit, int start, int end)
{
    if (start == end)
        return;
    memmove(edit->text + start, edit->text + end, edit->length - end);
    edit->length -= end - start;
    edit->dirty = true;
}

static void delete_line(struct editor *edit, int start, int end)
{
    if (end < edit->length) {
        erase_bytes(edit, start, end + 1);
        edit->cursor = start;
    } else if (start) {
        erase_bytes(edit, start - 1, end);
        edit->cursor = line_start(edit, start - 1);
    } else {
        erase_bytes(edit, 0, end);
        edit->cursor = 0;
        edit->dirty |= edit->final_newline;
        edit->final_newline = false;
    }
}

static bool move_vertical(struct editor *edit, int key, int start, int end)
{
    if (key != KEY_UP && key != KEY_DOWN)
        return false;
    if (edit->goal < 0)
        edit->goal = column_at(edit, start, edit->cursor);
    if (key == KEY_UP && start)
        start = line_start(edit, start - 1);
    else if (key == KEY_DOWN && end < edit->length)
        start = end + 1;
    else
        return true;

    end = line_end(edit, start);
    int last = end - (!edit->insert && end > start);
    int column = 0;
    while (start < last) {
        column += cell_width(edit->text[start], column);
        if (column > edit->goal)
            break;
        start++;
    }
    edit->cursor = start;
    return true;
}

static int load_file(struct editor *edit, const char *path)
{
    size_t len = strlen(path);
    if (len >= sizeof edit->path)
        return error("vi", "filename too long");
    memcpy(edit->path, path, len + 1);
    struct stat info;
    if (stat(path, &info) < 0)
        return 0;
    if (info.type != T_FILE || info.size > FILE_BYTES)
        return error(path, "cannot edit");
    int fd = open(path, O_READ);
    if (fd < 0)
        return error(path, "cannot open");
    int n = read(fd, edit->text, info.size);
    close(fd);
    if (n != info.size)
        return error(path, "read failed");
    /* Keep the last line's terminator apart from the separators between lines. */
    edit->final_newline = n && edit->text[n - 1] == '\n';
    edit->length = n - edit->final_newline;
    return 0;
}

static bool save_file(struct editor *edit, const char *path)
{
    if (!*path) {
        edit->message = "Give a filename with :w file";
        return false;
    }
    int fd = open(path, O_UPDATE);
    if (fd < 0)
        fd = open(path, O_WRITE);
    if (fd < 0) {
        edit->message = "Cannot open file for writing";
        return false;
    }
    int size = edit->length + edit->final_newline;
    if (edit->final_newline)
        edit->text[edit->length] = '\n';
    bool saved = write(fd, edit->text, size) == size && ftruncate(fd, size) == 0;
    close(fd);
    if (!saved) {
        edit->message = "Write failed";
        return false;
    }
    if (path != edit->path)
        memcpy(edit->path, path, strlen(path) + 1);
    edit->dirty = false;
    edit->message = "Written";
    return true;
}

static bool ex_command(struct editor *edit)
{
    char input[PATH_BYTES + 3];
    int n = 0;
    for (;;) {
        input[n] = 0;
        int offset = n - (edit->size.cols - 2);
        status_line(edit, ":", input + (offset > 0 ? offset : 0), "");
        int c = ioctl(0, TTY_KEY, 0);
        if (c < 0 || c == 27 || c == 3)
            return false;
        if (c == '\n' || c == '\r')
            break;
        if ((c == '\b' || c == 127) && n)
            n--;
        else if (c == 21)
            n = 0;
        else if (c >= ' ' && c <= '~' && n < (int)sizeof input - 1)
            input[n++] = c;
    }

    char *cmd = input;
    while (*cmd == ' ')
        cmd++;
    char *path = cmd;
    while (*path && *path != ' ')
        path++;
    if (*path)
        *path++ = 0;
    while (*path == ' ')
        path++;

    bool quit = !strcmp(cmd, "wq");
    if (quit || !strcmp(cmd, "w")) {
        if (strlen(path) >= sizeof edit->path) {
            edit->message = "Filename too long";
            return false;
        }
        bool saved = save_file(edit, *path ? path : edit->path);
        return saved && quit;
    }
    if (!*path && !strcmp(cmd, "q!"))
        return true;
    if (!*path && !strcmp(cmd, "q")) {
        if (!edit->dirty)
            return true;
        edit->message = "Unsaved changes. Use :q! to discard them";
    } else if (*cmd) {
        edit->message = "Use :w, :wq, :q or :q!";
    }
    return false;
}

static void insert_key(struct editor *edit, int c, int start, int end)
{
    if (c == 27 || c == 3) {
        edit->insert = false;
        if (edit->cursor > start)
            edit->cursor--;
    } else if (c == '\b' || c == 127) {
        if (edit->cursor) {
            erase_bytes(edit, edit->cursor - 1, edit->cursor);
            edit->cursor--;
        }
    } else if (c == KEY_LEFT && edit->cursor > start) {
        edit->cursor--;
    } else if (c == KEY_RIGHT && edit->cursor < end) {
        edit->cursor++;
    } else if (c == '\r' || c == '\n' || c == '\t' || (c >= ' ' && c <= '~')) {
        if (insert_byte(edit, edit->cursor, c == '\r' ? '\n' : c))
            edit->cursor++;
    }
}

int vi_main(int argc, char **argv)
{
    if (argc > 2)
        return error("vi", "expected at most one filename");
    struct editor edit;
    if (!istty(0) || ioctl(1, TTY_SIZE, &edit.size) < 0)
        return error("vi", "needs a terminal");
    edit.path[0] = 0;
    edit.length = edit.cursor = edit.top = edit.left = 0;
    edit.goal = -1;
    edit.message = 0;
    edit.insert = edit.dirty = edit.final_newline = false;
    if (argc == 2 && load_file(&edit, argv[1]))
        return 1;

    int pending = 0;
    ioctl(1, TTY_CLEAR, 0);
    for (;;) {
        redraw(&edit);
        int c = ioctl(0, TTY_KEY, 0);
        if (c < 0)
            break;
        edit.message = 0;
        int start = line_start(&edit, edit.cursor), end = line_end(&edit, edit.cursor);
        if (edit.insert) {
            if (!move_vertical(&edit, c, start, end)) {
                edit.goal = -1;
                insert_key(&edit, c, start, end);
            }
            continue;
        }
        if (c == ':' && ex_command(&edit))
            break;
        if ((c == 'd' || c == 'g') && c != pending) {
            pending = c;
            continue;
        }
        pending = 0;
        if (c == 'j' || c == 'k')
            c = c == 'j' ? KEY_DOWN : KEY_UP;
        if (move_vertical(&edit, c, start, end))
            continue;
        edit.goal = -1;
        int last = end - (end > start);
        switch (c) {
        case KEY_LEFT: case 'h':
            if (edit.cursor > start)
                edit.cursor--;
            break;
        case KEY_RIGHT: case 'l':
            if (edit.cursor < last)
                edit.cursor++;
            break;
        case '0':
            edit.cursor = start;
            break;
        case '$':
            edit.cursor = last;
            break;
        case 'g':
            edit.cursor = 0;
            break;
        case 'G':
            edit.cursor = line_start(&edit, edit.length);
            break;
        case 'x':
            if (edit.cursor < end) {
                erase_bytes(&edit, edit.cursor, edit.cursor + 1);
                if (edit.cursor == last && last > start)
                    edit.cursor--;
            }
            break;
        case 'd':
            delete_line(&edit, start, end);
            break;
        case 'i':
            edit.insert = true;
            break;
        case 'I':
            edit.cursor = start;
            edit.insert = true;
            break;
        case 'a':
            edit.cursor += edit.cursor < end;
            edit.insert = true;
            break;
        case 'A':
            edit.cursor = end;
            edit.insert = true;
            break;
        case 'o': case 'O': {
            int at = c == 'o' ? end : start;
            if (insert_byte(&edit, at, '\n')) {
                edit.cursor = at + (c == 'o');
                edit.insert = true;
            }
            break;
        }
        }
    }
    ioctl(1, TTY_CLEAR, 0);
    return 0;
}
