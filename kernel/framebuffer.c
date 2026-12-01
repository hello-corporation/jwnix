#include <framebuffer.h>
#include <terminal.h>
#include "font.h"

static struct {
    volatile u32 *pixels;
    u32 width, height, stride, scale;
    u32 colors[16];
} screen;

void framebuffer_init(volatile u32 *pixels, u32 width, u32 height, u32 stride, bool rgb)
{
    static const u32 vga_colors[] = {
        0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
        0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff
    };

    screen.pixels = pixels;
    screen.width = width;
    screen.height = height;
    screen.stride = stride;
    u32 scale_x = width / (VGA_WIDTH * FONT_WIDTH);
    u32 scale_y = height / (VGA_HEIGHT * FONT_HEIGHT);
    screen.scale = scale_x < scale_y ? scale_x : scale_y;

    for (u32 i = 0; i < 16; i++) {
        u32 color = vga_colors[i];
        /* GOP's RGB format stores the red byte at the lowest address. */
        screen.colors[i] = rgb ? ((color & 0xff) << 16) | (color & 0xff00) | (color >> 16)
                               : color;
    }
}

void framebuffer_clear(void)
{
    for (u32 y = 0; y < screen.height; y++) {
        volatile u32 *line = screen.pixels + (size_t)y * screen.stride;
        for (u32 x = 0; x < screen.width; x++)
            line[x] = 0;
    }
}

void framebuffer_scroll(void)
{
    u32 height = FONT_HEIGHT * screen.scale;
    u32 width = VGA_WIDTH * FONT_WIDTH * screen.scale;
    size_t offset = (size_t)height * screen.stride;
    for (u32 y = 0; y < VGA_HEIGHT * height; y++) {
        volatile u32 *line = screen.pixels + (size_t)y * screen.stride;
        for (u32 x = 0; x < width; x++)
            line[x] = y < (VGA_HEIGHT - 1) * height ? line[offset + x] : 0;
    }
}

void framebuffer_putentryat(u16 entry, u32 column, u32 row)
{
    u8 character = entry & 0xff;
    if (character < ' ' || character > '~')
        character = '?';

    const u8 *glyph = font[character - ' '];
    const u32 fg = screen.colors[(entry >> 8) & 0xf];
    const u32 bg = screen.colors[entry >> 12];
    const u32 scale = screen.scale;
    volatile u32 *line = screen.pixels + (size_t)row * FONT_HEIGHT * scale * screen.stride
                                      + column * FONT_WIDTH * scale;
    for (u32 y = 0; y < FONT_HEIGHT; y++) {
        u8 bits = y < sizeof(font[0]) ? glyph[y] : 0;
        for (u32 dy = 0; dy < scale; dy++, line += screen.stride) {
            for (u32 x = 0; x < FONT_WIDTH; x++) {
                u32 color = bits & (0x80 >> x) ? fg : bg;
                for (u32 dx = 0; dx < scale; dx++)
                    line[x * scale + dx] = color;
            }
        }
    }
}

void framebuffer_cursor(u32 column, u32 row)
{
    u32 scale = screen.scale;
    u32 y = (row * FONT_HEIGHT + FONT_HEIGHT - 2) * scale;
    volatile u32 *line = screen.pixels + (size_t)y * screen.stride + column * FONT_WIDTH * scale;
    for (u32 dy = 0; dy < 2 * scale; dy++, line += screen.stride)
        for (u32 x = 0; x < FONT_WIDTH * scale; x++)
            line[x] ^= screen.colors[15];
}
