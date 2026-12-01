#ifndef JWNIX_UART_H
#define JWNIX_UART_H

#include <types.h>

#define COM1 0x3f8
#define COM2 0x2f8

bool uart_init(u16 port);
int uart_get(u16 port);
void uart_put(u16 port, u8 c);

#endif
