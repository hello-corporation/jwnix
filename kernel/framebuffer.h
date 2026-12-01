#ifndef JWNIX_FRAMEBUFFER_H
#define JWNIX_FRAMEBUFFER_H

#include <types.h>

#define FONT_WIDTH  8
#define FONT_HEIGHT 16

void framebuffer_init(volatile u32 *pixels, u32 width, u32 height, u32 stride, bool rgb);
void framebuffer_clear(void);
void framebuffer_scroll(void);
void framebuffer_putentryat(u16 entry, u32 column, u32 row);
void framebuffer_cursor(u32 column, u32 row);

#endif
