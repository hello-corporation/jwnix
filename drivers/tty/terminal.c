#include <framebuffer.h>
#include <io.h>
#include "keyboard.h"
#include <terminal.h>
#include <uart.h>

#define TEXT 0x0700

static volatile u16 *const vga = (volatile u16 *)0xb8000;
static bool graphics, serial, cursor_visible;
static unsigned row, col;

static void screen_clear(void)
{
    if (graphics) {
        framebuffer_clear();
    } else {
        for (unsigned i = 0; i < TTY_COLS * TTY_ROWS; i++)
            vga[i] = TEXT | ' ';
    }
}

void terminal_init(bool use_graphics)
{
    graphics = use_graphics;
    serial = uart_init(COM1);
    screen_clear();
}

static void serial_write(const char *s)
{
    while (*s)
        uart_put(COM1, *s++);
}

static void serial_number(unsigned n)
{
    if (n >= 10)
        uart_put(COM1, '0' + n / 10);
    uart_put(COM1, '0' + n % 10);
}

static void screen_put(unsigned x, u8 c)
{
    if (graphics)
        framebuffer_putentryat(TEXT | c, x, row);
    else
        vga[row * TTY_COLS + x] = TEXT | c;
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
        unsigned cursor = row * TTY_COLS + col;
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
        uart_put(COM1, ';');
        serial_number(col + 1);
        uart_put(COM1, 'H');
    }
}

void terminal_erase(void)
{
    hide_cursor();
    for (unsigned x = col; x < TTY_COLS; x++)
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
            uart_put(COM1, '\r');
        uart_put(COM1, c);
        if (c == '\b') {
            uart_put(COM1, ' ');
            uart_put(COM1, '\b');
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
                col = TTY_COLS;
                row--;
            }
            col--;
            screen_put(col, ' ');
        }
    } else if (c >= ' ') {
        screen_put(col, c);
        if (++col == TTY_COLS) {
            col = 0;
            row++;
        }
    }
    if (row == TTY_ROWS) {
        row--;
        if (graphics) {
            framebuffer_scroll();
        } else {
            for (unsigned i = 0; i < row * TTY_COLS; i++)
                vga[i] = vga[i + TTY_COLS];
            for (unsigned i = 0; i < TTY_COLS; i++)
                vga[row * TTY_COLS + i] = TEXT | ' ';
        }
    }
    vga_cursor();
}

void terminal_writestring(const char *str)
{
    while (*str)
        terminal_putchar(*str++);
}

/* Give an ANSI key sequence time to arrive while accepting a lone Escape. */
static int serial_next(void)
{
    for (unsigned i = 0; i < 4096; i++) {
        int c = uart_get(COM1);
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
        int c = pending >= 0 ? pending : uart_get(COM1);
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
