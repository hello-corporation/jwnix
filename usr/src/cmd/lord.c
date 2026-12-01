#include <commands.h>
#include <uart.h>
#include <unix.h>

static u64 cycles(void)
{
    u32 low, high;
    asm volatile("rdtsc" : "=a"(low), "=d"(high));
    return ((u64)high << 32) | low;
}

static int serial_get(u64 deadline)
{
    for (;;) {
        int c = uart_get(COM2);
        if (c >= 0)
            return c;
        if (cycles() >= deadline)
            return -1;
        asm volatile("pause");
    }
}

static int stream(int fd, u64 deadline)
{
    int high = serial_get(deadline), low = serial_get(deadline);
    if (high < 0 || low < 0)
        return -1;
    int size = (high << 8) | low;
    while (size > 0) {
        u8 block[128];
        int count = size < (int)sizeof block ? size : (int)sizeof block;
        for (int i = 0; i < count; i++) {
            int byte = serial_get(deadline);
            if (byte < 0)
                return -1;
            block[i] = byte;
        }
        if (write(fd, block, count) != count)
            return -1;
        size -= count;
    }
    return 0;
}

static int relay_request(void)
{
    u8 prompt[FILE_BYTES], overflow;
    int len = 0, count = 0;
    while (len < FILE_BYTES &&
           (count = read(0, prompt + len, FILE_BYTES - len)) > 0)
        len += count;
    if (count < 0)
        return error("lord", "cannot read prompt");
    if (len == FILE_BYTES && read(0, &overflow, 1) > 0)
        return error("lord", "prompt is longer than 8 KiB");
    if (!len)
        return error("lord", "empty prompt");

    for (const char *p = "JWL1"; *p; p++)
        uart_put(COM2, *p);
    uart_put(COM2, len >> 8);
    uart_put(COM2, len);
    for (int i = 0; i < len; i++)
        uart_put(COM2, prompt[i]);

    if (serial_get(cycles() + 3000000000ULL) != 'L')
        return error("lord", "no reply from the COM2 host relay");
    u64 deadline = cycles() + 900000000000ULL;
    int status = serial_get(deadline);
    if (status < 0 || stream(1, deadline) < 0 || stream(2, deadline) < 0)
        return error("lord", "incomplete reply from the COM2 host relay");
    return status;
}

int lord(int argc, char **argv)
{
    static bool busy;
    if (argc != 1)
        return error(argv[0], "send one text prompt on stdin, authentication is on the relay host");
    if (busy)
        return error(argv[0], "COM2 host relay busy");
    if (!uart_init(COM2))
        return error(argv[0], "COM2 host relay unavailable");
    busy = true;
    int status = relay_request();
    busy = false;
    return status;
}
