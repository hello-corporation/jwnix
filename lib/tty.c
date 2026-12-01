#include <string.h>
#include <tty.h>

static void (*terminal_idle)(void);
static int pending, line_end, line_pos;
static bool eof;
static u8 line[LINE_BYTES];

static void outb(u16 port, u8 value)
{
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static u8 inb(u16 port)
{
    u8 value;
    asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

bool uart_init(u16 port)
{
    if (inb(port + 5) == 0xff)
        return false;
    outb(port + 1, 0);
    outb(port + 3, 0x80);
    outb(port, 1);                 /* 115200 baud */
    outb(port + 1, 0);
    outb(port + 3, 3);             /* 8 data bits, no parity, one stop bit */
    outb(port + 2, 0xc7);
    outb(port + 4, 3);
    return true;
}

int uart_get(u16 port)
{
    return (inb(port + 5) & 1) ? inb(port) : -1;
}

void uart_put(u16 port, u8 c)
{
    while (!(inb(port + 5) & 0x20))
        asm volatile("pause");
    outb(port, c);
}

bool terminal_init(void (*idle)(void))
{
    terminal_idle = idle;
    pending = -1;
    line_end = line_pos = 0;
    eof = false;
    return uart_init(COM1);
}

void terminal_writestring(const char *str)
{
    while (*str)
        uart_put(COM1, *str++);
}

void terminal_putchar(u8 c)
{
    if (c == '\n')
        uart_put(COM1, '\r');
    uart_put(COM1, c);
    if (c == '\b')
        terminal_writestring(" \b");
}

static void coordinate(unsigned n)
{
    if (n >= 10)
        uart_put(COM1, '0' + n / 10);
    uart_put(COM1, '0' + n % 10);
}

/* Accept Escape on its own as well as the start of a terminal key. */
static int next_byte(void)
{
    for (unsigned i = 0; i < 4096; i++) {
        int c = uart_get(COM1);
        if (c >= 0)
            return c;
    }
    return -1;
}

static int tty_key(void)
{
    int c = pending;
    pending = -1;
    while (c < 0) {
        c = uart_get(COM1);
        if (c < 0) {
            if (terminal_idle)
                terminal_idle();
            else
                asm volatile("pause");
        }
    }
    if (c != 27)
        return c;

    int next = next_byte();
    if (next >= '1' && next <= '3')
        return KEY_ALT_1 + next - '1';
    if (next != '[' && next != 'O') {
        pending = next;
        return c;
    }

    int end = next_byte();
    if (next == '[' && end == '[')
        return next_byte() == 'A' ? KEY_F1 : 0;
    unsigned parameter = 0;
    for (int i = 0; i < 8 && end >= ' ' && end < '@'; i++) {
        if (end >= '0' && end <= '9')
            parameter = parameter * 10 + end - '0';
        end = next_byte();
    }
    if (end == 'P' || (end == '~' && parameter == 11))
        return KEY_F1;
    if (end == '~' && parameter == 21)
        return KEY_F10;
    static const int arrows[] = { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT };
    return end >= 'A' && end <= 'D' ? arrows[end - 'A'] : 0;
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
        terminal_writestring("\033[");
        coordinate(cursor->row + 1);
        uart_put(COM1, ';');
        coordinate(cursor->col + 1);
        uart_put(COM1, 'H');
        return 0;
    }
    case TTY_ERASE:
        terminal_writestring("\033[K");
        return 0;
    case TTY_CLEAR:
        terminal_writestring("\033[2J\033[H");
        return 0;
    default:
        return -1;
    }
}

int terminal_read(void *data, int count)
{
    if (line_pos == line_end && !eof) {
        line_pos = line_end = 0;
        for (;;) {
            int c = tty_key();
            if (c == 4) {
                eof = true;
                break;
            }
            if (c == 3) {
                terminal_writestring("^C\r\n");
                line[0] = '\n';
                line_end = 1;
                break;
            }
            if (c == '\r' || c == '\n') {
                line[line_end++] = '\n';
                terminal_putchar('\n');
                break;
            }
            if (c == '\b' || c == 127 || c == 21) {
                int keep = c == 21 || !line_end ? 0 : line_end - 1;
                while (line_end > keep) {
                    line_end--;
                    terminal_putchar('\b');
                }
            } else if ((c == '\t' || (c >= ' ' && c <= '~')) && line_end < (int)sizeof line - 1) {
                line[line_end++] = c == '\t' ? ' ' : c;
                terminal_putchar(line[line_end - 1]);
            }
        }
    }
    if (count > line_end - line_pos)
        count = line_end - line_pos;
    if (!count)
        eof = false;
    memcpy(data, line + line_pos, count);
    line_pos += count;
    return count;
}
