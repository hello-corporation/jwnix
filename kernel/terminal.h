#ifndef JWNIX_TERMINAL_H
#define JWNIX_TERMINAL_H

#include <types.h>

#define VGA_WIDTH 80
#define VGA_HEIGHT 25

void terminal_init(bool graphics, bool ps2_keyboard);
void terminal_putchar(u8 c);
void terminal_writestring(const char *str);
int terminal_getchar(void);

#endif
