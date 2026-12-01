#include <io.h>
#include <uart.h>

bool uart_init(u16 port)
{
    if (inb(port + 5) == 0xff)
        return false;
    outb(port + 1, 0);
    outb(port + 3, 0x80);
    outb(port, 1);                 /* 115200 baud */
    outb(port + 1, 0);
    outb(port + 3, 3);             /* 8 data bits, no parity, one stop bit */
    outb(port + 2, 0xc7);
    outb(port + 4, 3);
    return true;
}

int uart_get(u16 port)
{
    return (inb(port + 5) & 1) ? inb(port) : -1;
}

void uart_put(u16 port, u8 c)
{
    while (!(inb(port + 5) & 0x20))
        asm volatile("pause");
    outb(port, c);
}
