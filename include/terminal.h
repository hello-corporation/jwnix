#ifndef JWNIX_TERMINAL_H
#define JWNIX_TERMINAL_H

#include <syscall.h>
#include <types.h>

void terminal_init(bool graphics);
void terminal_putchar(u8 c);
void terminal_writestring(const char *str);
void terminal_move(unsigned row, unsigned col);
void terminal_erase(void);
void terminal_clear(void);
int terminal_getchar(void);
int terminal_read(void *data, int count);
int terminal_ioctl(int request, void *arg);

#endif
