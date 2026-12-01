#include <editor.h>
#include <string.h>
#include <workspace.h>

enum pane { FILES, EDITOR, TERMINAL, HELP };

enum {
    FIRST_FILE_ROW = 3,
    STATUS_ROW = TTY_ROWS - 2,
    FILE_ROWS = STATUS_ROW - FIRST_FILE_ROW,
};

struct browser {
    int selected, top, count;
    struct dirent entry;
    const char *message;
};

static void move(int row)
{
    struct tty_cursor cursor = { row, 0 };
    ioctl(1, TTY_MOVE, &cursor);
}

static void heading(enum pane pane, const char *stage)
{
    static const char tabs[][9] = { "Files", "Editor", "Terminal", "Help" };
    move(0);
    print(1, " Shaddai  ");
    for (int i = FILES; i <= HELP; i++) {
        if (i == (int)pane)
            print(1, "\033[7m");
        print(1, tabs[i]);
        print(1, "\033[0m  ");
    }
    move(1);
    print(1, stage);
}

static void screen_line(int row, const char *text)
{
    char cells[TTY_COLS - 1];
    int len = 0;
    while (*text && len < (int)sizeof cells) {
        u8 c = *text++;
        cells[len++] = c >= ' ' && c <= '~' ? c : '?';
    }
    move(row);
    write(1, cells, len);
    ioctl(1, TTY_ERASE, 0);
}

/* Keep the cwd buffer off the stack while vi processes a command. */
static __attribute__((noinline)) void draw_browser(struct browser *browser)
{
    char cwd[PATH_BYTES];
    screen_line(2, getcwd(cwd, sizeof cwd) < 0 ? "Cannot get directory" : cwd);
    if (browser->selected < browser->top)
        browser->top = browser->selected;
    if (browser->selected >= browser->top + FILE_ROWS)
        browser->top = browser->selected - FILE_ROWS + 1;

    int fd = open(".", O_READ);
    struct dirent entry = { .name = "..", .type = T_DIRECTORY };
    int count = 0, row = FIRST_FILE_ROW;
    do {
        if (count == browser->selected)
            browser->entry = entry;
        if (count >= browser->top && row < STATUS_ROW) {
            char label[NAME_BYTES + 3];
            label[0] = count == browser->selected ? '>' : ' ';
            label[1] = ' ';
            size_t len = strlen(entry.name);
            memcpy(label + 2, entry.name, len);
            len += 2;
            if (entry.type == T_DIRECTORY)
                label[len++] = '/';
            label[len] = 0;
            screen_line(row++, label);
        }
        count++;
    } while (fd >= 0 && readdir(fd, &entry) > 0);

    const char *hint = browser->message;
    if (fd >= 0)
        close(fd);
    else
        hint = "Cannot list directory";
    browser->count = count;
    while (row < STATUS_ROW)
        screen_line(row++, "");
    screen_line(STATUS_ROW, hint ? hint : "Up/Down or j/k Select   Enter Open   Left or h Parent");
}

static bool browser_key(struct browser *browser, struct editor *edit, int c)
{
    browser->message = 0;
    if (c == KEY_UP || c == 'k') {
        if (browser->selected)
            browser->selected--;
    } else if (c == KEY_DOWN || c == 'j') {
        if (browser->selected + 1 < browser->count)
            browser->selected++;
    } else if (c == KEY_LEFT || c == 'h' || c == '\r' || c == '\n' || c == 'e') {
        const struct dirent *entry = &browser->entry;
        bool parent = c == KEY_LEFT || c == 'h';
        if (parent || entry->type == T_DIRECTORY) {
            if (chdir(parent ? ".." : entry->name) < 0)
                browser->message = "Cannot enter directory";
            else
                browser->selected = browser->top = 0;
        } else if (entry->type != T_FILE) {
            browser->message = "Run this command in Terminal";
        } else if (edit->dirty) {
            browser->message = "Save or close the open buffer in Editor";
        } else if (editor_open(edit, entry->name, true) < 0) {
            browser->message = edit->message;
        } else {
            return true;
        }
    }
    return false;
}

static void help(void)
{
    screen_line(3, "Files     Up/Down or j/k to select, Enter to open, Left or h for parent.");
    screen_line(5, "Editor    i to insert, Esc for normal mode, :w to save, :q to close.");
    screen_line(6, "          :wq saves and closes, :q! discards the buffer.");
    screen_line(8, "Terminal  Opens in the Files directory. Ctrl+D returns to the workspace.");
    screen_line(10, "Alt+1 Files   Alt+2 Editor   Alt+3 Terminal");
    screen_line(11, "F1 Help   Esc Back   F10 or Ctrl+Q Exit");
}

int shaddai_workspace(const char *stage, const char *path)
{
    enum pane pane = FILES, previous = FILES;
    struct browser browser = {0};
    struct editor edit;
    if (!istty(0) || ioctl(1, TTY_SIZE, &edit.size) < 0)
        return error("shaddai", "needs a terminal");
    struct stat info;
    if (path && stat(path, &info) == 0 && info.type == T_DIRECTORY) {
        if (chdir(path) < 0)
            return error(path, "cannot enter directory");
        path = 0;
    }
    if (editor_open(&edit, path, true) < 0)
        return error(path ? path : "shaddai", edit.message);
    if (path)
        pane = EDITOR;

    int drawn = -1;
    for (;;) {
        if (drawn != (int)pane) {
            ioctl(1, TTY_CLEAR, 0);
            heading(pane, stage);
            screen_line(TTY_ROWS - 1, "Alt+1 Files   Alt+2 Editor   Alt+3 Terminal   F1 Help   F10 Exit");
            if (pane == HELP)
                help();
            drawn = pane;
        }
        if (pane == FILES)
            draw_browser(&browser);
        if (pane == EDITOR)
            editor_draw(&edit, 2, STATUS_ROW);

        int c = ioctl(0, TTY_KEY, 0);
        if (c < 0)
            break;
        if (c == KEY_F10 || c == 17 || (pane == FILES && c == 'q')) {
            if (!edit.dirty)
                break;
            screen_line(TTY_ROWS - 1, "Discard unsaved changes? y/N");
            c = ioctl(0, TTY_KEY, 0);
            if (c == 'y' || c == 'Y')
                break;
            drawn = -1;
        } else if (c == KEY_F1 || (pane == FILES && c == '?')) {
            if (pane == HELP)
                pane = previous;
            else {
                previous = pane;
                pane = HELP;
            }
        } else if (c == KEY_ALT_1 || (c == 27 && pane == HELP)) {
            pane = pane == HELP && c == 27 ? previous : FILES;
        } else if (c == KEY_ALT_2) {
            pane = EDITOR;
        } else if (c == KEY_ALT_3) {
            ioctl(1, TTY_CLEAR, 0);
            heading(TERMINAL, stage);
            move(2);
            print(1, "Ctrl+D returns to Shaddai.\n\n");
            workspace_shell(stage);
            browser.selected = browser.top = 0;
            drawn = -1;
        } else if (pane == FILES && browser_key(&browser, &edit, c)) {
            pane = EDITOR;
        } else if (pane == EDITOR && editor_key(&edit, c, STATUS_ROW)) {
            editor_open(&edit, 0, true);
            pane = FILES;
        }
    }
    ioctl(1, TTY_CLEAR, 0);
    return 0;
}
