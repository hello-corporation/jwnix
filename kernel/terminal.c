#include <framebuffer.h>
#include <io.h>
#include <keyboard.h>
#include <terminal.h>

#define COM1 0x3f8
#define TEXT 0x0700

static volatile u16 *const vga = (volatile u16 *)0xb8000;
static bool graphics, serial, cursor_visible;
static unsigned row, col;

static void screen_clear(void)
{
    if (graphics) {
        framebuffer_clear();
    } else {
        for (unsigned i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
            vga[i] = TEXT | ' ';
    }
}

void terminal_init(bool use_graphics)
{
    graphics = use_graphics;
    serial = inb(COM1 + 5) != 0xff;
    if (serial) {
        outb(COM1 + 1, 0);
        outb(COM1 + 3, 0x80);       /* set the divisor for 115200 baud */
        outb(COM1, 1);
        outb(COM1 + 1, 0);
        outb(COM1 + 3, 3);          /* 8 data bits, no parity, one stop bit */
        outb(COM1 + 2, 0xc7);
        outb(COM1 + 4, 3);
    }
    screen_clear();
}

static void serial_put(u8 c)
{
    while (!(inb(COM1 + 5) & 0x20))
        asm volatile("pause");
    outb(COM1, c);
}

static void serial_write(const char *s)
{
    while (*s)
        serial_put(*s++);
}

static void serial_number(unsigned n)
{
    if (n >= 10)
        serial_put('0' + n / 10);
    serial_put('0' + n % 10);
}

static void screen_put(unsigned x, u8 c)
{
    if (graphics)
        framebuffer_putentryat(TEXT | c, x, row);
    else
        vga[row * VGA_WIDTH + x] = TEXT | c;
}

static void hide_cursor(void)
{
    if (cursor_visible) {
        framebuffer_cursor(col, row);
        cursor_visible = false;
    }
}

static void vga_cursor(void)
{
    if (!graphics) {
        unsigned cursor = row * VGA_WIDTH + col;
        outb(0x3d4, 0x0f);
        outb(0x3d5, cursor);
        outb(0x3d4, 0x0e);
        outb(0x3d5, cursor >> 8);
    }
}

void terminal_move(unsigned y, unsigned x)
{
    hide_cursor();
    row = y;
    col = x;
    vga_cursor();
    if (serial) {
        serial_write("\033[");
        serial_number(row + 1);
        serial_put(';');
        serial_number(col + 1);
        serial_put('H');
    }
}

void terminal_erase(void)
{
    hide_cursor();
    for (unsigned x = col; x < VGA_WIDTH; x++)
        screen_put(x, ' ');
    if (serial)
        serial_write("\033[K");
}

void terminal_clear(void)
{
    hide_cursor();
    screen_clear();
    row = col = 0;
    vga_cursor();
    if (serial)
        serial_write("\033[2J\033[H");
}

void terminal_putchar(u8 c)
{
    if (c == '\t') {
        do {
            terminal_putchar(' ');
        } while (col % 8);
        return;
    }
    hide_cursor();
    if (serial) {
        if (c == '\n')
            serial_put('\r');
        serial_put(c);
        if (c == '\b') {
            serial_put(' ');
            serial_put('\b');
        }
    }
    if (c == '\r') {
        col = 0;
    } else if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\b') {
        if (col || row) {
            if (!col) {
                col = VGA_WIDTH;
                row--;
            }
            col--;
            screen_put(col, ' ');
        }
    } else if (c >= ' ') {
        screen_put(col, c);
        if (++col == VGA_WIDTH) {
            col = 0;
            row++;
        }
    }
    if (row == VGA_HEIGHT) {
        row--;
        if (graphics) {
            framebuffer_scroll();
        } else {
            for (unsigned i = 0; i < row * VGA_WIDTH; i++)
                vga[i] = vga[i + VGA_WIDTH];
            for (unsigned i = 0; i < VGA_WIDTH; i++)
                vga[row * VGA_WIDTH + i] = TEXT | ' ';
        }
    }
    vga_cursor();
}

void terminal_writestring(const char *str)
{
    while (*str)
        terminal_putchar(*str++);
}

static int serial_input(void)
{
    return (inb(COM1 + 5) & 1) ? inb(COM1) : -1;
}

/* Give an ANSI key sequence time to arrive while accepting a lone Escape. */
static int serial_next(void)
{
    for (unsigned i = 0; i < 4096; i++) {
        int c = serial_input();
        if (c >= 0)
            return c;
    }
    return -1;
}

int terminal_getchar(void)
{
    if (graphics && !cursor_visible) {
        framebuffer_cursor(col, row);
        cursor_visible = true;
    }
    if (serial) {
        static int pending = -1;
        int c = pending >= 0 ? pending : serial_input();
        pending = -1;
        if (c == 27) {
            int next = serial_next();
            if (next == '[' || next == 'O') {
                int end = serial_next();
                for (int i = 0; i < 8 && end >= ' ' && end < '@'; i++)
                    end = serial_next();
                static const int arrows[] = { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT };
                return end >= 'A' && end <= 'D' ? arrows[end - 'A'] : 0;
            }
            pending = next;
        }
        if (c >= 0)
            return c;
    }
    return keyboard_getchar();
}
