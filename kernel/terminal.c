#include <framebuffer.h>
#include <io.h>
#include <keyboard.h>
#include <terminal.h>

#define COM1 0x3f8
#define TEXT 0x0700

static volatile u16 *const vga = (volatile u16 *)0xb8000;
static bool graphics, ps2, serial;
static unsigned row, col;

void terminal_init(bool use_graphics, bool ps2_keyboard)
{
    graphics = use_graphics;
    ps2 = ps2_keyboard;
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
    if (graphics)
        framebuffer_clear();
    else
        for (unsigned i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
            vga[i] = TEXT | ' ';
}

static void serial_put(u8 c)
{
    while (!(inb(COM1 + 5) & 0x20))
        asm volatile("pause");
    outb(COM1, c);
}

static void screen_put(u8 c)
{
    if (graphics)
        framebuffer_putentryat(TEXT | c, col, row);
    else
        vga[row * VGA_WIDTH + col] = TEXT | c;
}

void terminal_putchar(u8 c)
{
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
            screen_put(' ');
        }
    } else if (c == '\t') {
        do {
            terminal_putchar(' ');
        } while (col % 8);
        return;
    } else if (c >= ' ') {
        screen_put(c);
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
    if (!graphics) {
        unsigned cursor = row * VGA_WIDTH + col;
        outb(0x3d4, 0x0f);
        outb(0x3d5, cursor);
        outb(0x3d4, 0x0e);
        outb(0x3d5, cursor >> 8);
    }
}

void terminal_writestring(const char *str)
{
    while (*str)
        terminal_putchar(*str++);
}

int terminal_getchar(void)
{
    if (serial && (inb(COM1 + 5) & 1))
        return inb(COM1);
    return ps2 ? keyboard_getchar() : 0;
}
