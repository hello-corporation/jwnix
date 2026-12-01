#include <task.h>
#include <tty.h>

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
        task_yield();
    }
}

static int stream(int fd, u64 deadline)
{
    int high = serial_get(deadline);
    int low = serial_get(deadline);
    if (high < 0 || low < 0)
        return -1;
    int size = (high << 8) | low;
    bool written = true;
    while (size > 0) {
        u8 block[128];
        int count = size < (int)sizeof block ? size : (int)sizeof block;
        for (int i = 0; i < count; i++) {
            int byte = serial_get(deadline);
            if (byte < 0)
                return -1;
            block[i] = byte;
        }
        /* Drain the whole frame even if a downstream reader has closed. */
        if (written && write(fd, block, count) != count)
            written = false;
        size -= count;
    }
    return written ? 0 : 1;
}

static int exchange(const u8 *prompt, int len)
{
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
    int out = status < 0 ? -1 : stream(1, deadline);
    int err = out < 0 ? -1 : stream(2, deadline);
    if (err < 0)
        return error("lord", "incomplete reply from the COM2 host relay");
    if (out || err)
        return error("lord", "write failed");
    return status;
}

int lord(int argc, char **argv)
{
    if (argc != 1)
        return error(argv[0], "send one text prompt on stdin");

    u8 prompt[FILE_BYTES], overflow;
    int len = read_up_to(0, prompt, sizeof prompt);
    if (len < 0)
        return error("lord", "cannot read prompt");
    if (len == FILE_BYTES) {
        int count = read(0, &overflow, 1);
        if (count < 0)
            return error("lord", "cannot read prompt");
        if (count)
            return error("lord", "prompt is longer than 8 KiB");
    }
    if (!len)
        return error("lord", "empty prompt");

    static bool busy;
    while (busy)
        task_yield();
    if (!uart_init(COM2))
        return error("lord", "COM2 host relay unavailable");

    busy = true;
    int status = exchange(prompt, len);
    busy = false;
    return status;
}
