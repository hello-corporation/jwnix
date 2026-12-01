#ifndef JWNIX_TERMINAL_H
#define JWNIX_TERMINAL_H

#include <syscall.h>
#include <types.h>

#define VGA_WIDTH TTY_COLS
#define VGA_HEIGHT TTY_ROWS

void terminal_init(bool graphics);
void terminal_putchar(u8 c);
void terminal_writestring(const char *str);
void terminal_move(unsigned row, unsigned col);
void terminal_erase(void);
void terminal_clear(void);
int terminal_getchar(void);

#endif
