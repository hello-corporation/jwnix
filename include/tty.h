#ifndef JWNIX_TTY_H
#define JWNIX_TTY_H

#include <unix.h>

#define COM1 0x3f8
#define COM2 0x2f8

bool uart_init(u16 port);
int uart_get(u16 port);
void uart_put(u16 port, u8 c);

bool terminal_init(void (*idle)(void));
void terminal_putchar(u8 c);
void terminal_writestring(const char *str);
int terminal_read(void *data, int count);
int terminal_ioctl(int request, void *arg);

#endif
