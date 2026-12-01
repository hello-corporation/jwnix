#include <string.h>
#include <task.h>
#include <terminal.h>

static int tty_key(void)
{
    int c;
    while (!(c = terminal_getchar()))
        task_yield();
    return c;
}

int terminal_ioctl(int request, void *arg)
{
    switch (request) {
    case TTY_KEY:
        return tty_key();
    case TTY_SIZE:
        if (!arg)
            return -1;
        *(struct tty_size *)arg = (struct tty_size){ TTY_ROWS, TTY_COLS };
        return 0;
    case TTY_MOVE: {
        const struct tty_cursor *cursor = arg;
        if (!cursor || (unsigned)cursor->row >= TTY_ROWS || (unsigned)cursor->col >= TTY_COLS)
            return -1;
        terminal_move(cursor->row, cursor->col);
        return 0;
    }
    case TTY_ERASE:
        terminal_erase();
        return 0;
    case TTY_CLEAR:
        terminal_clear();
        return 0;
    default:
        return -1;
    }
}

int terminal_read(void *data, int count)
{
    static u8 line[512];
    static int end, pos;
    static bool eof;
    if (pos == end && !eof) {
        pos = end = 0;
        for (;;) {
            int c = tty_key();
            if (c == 4) {
                eof = true;
                break;
            }
            if (c == '\r' || c == '\n') {
                line[end++] = '\n';
                terminal_putchar('\n');
                break;
            }
            if ((c == '\b' || c == 127) && end) {
                end--;
                terminal_putchar('\b');
            } else if ((c == '\t' || (c >= ' ' && c <= '~')) && end < (int)sizeof line - 1) {
                line[end++] = c == '\t' ? ' ' : c;
                terminal_putchar(line[end - 1]);
            }
        }
    }
    if (count > end - pos)
        count = end - pos;
    if (!count)
        eof = false;
    memcpy(data, line + pos, count);
    pos += count;
    return count;
}
