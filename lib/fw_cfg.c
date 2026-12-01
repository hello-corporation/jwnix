#include <firmware.h>
#include <string.h>
#include <unix.h>

static void select_file(u16 key)
{
    asm volatile("outw %0, %1" : : "a"(key), "d"((u16)0x510));
}

static u8 next_byte(void)
{
    u8 byte;
    asm volatile("inb %1, %0" : "=a"(byte) : "d"((u16)0x511));
    return byte;
}

static unsigned read_be(unsigned bytes)
{
    unsigned value = 0;
    while (bytes--)
        value = (value << 8) | next_byte();
    return value;
}

bool workspace_requested(const char *stage)
{
    static const char key[] = "opt/jwnix/workspace";
    select_file(0);
    if (read_be(4) != 0x51454d55)  /* QEMU */
        return false;

    select_file(0x19);
    unsigned count = read_be(4);
    while (count--) {
        unsigned size = read_be(4);
        unsigned selector = read_be(2);
        read_be(2);  /* Reserved. */
        char name[56];
        for (unsigned i = 0; i < sizeof name; i++)
            name[i] = next_byte();
        char value[16];
        if (memcmp(name, key, sizeof key) || !size || size >= sizeof value)
            continue;
        select_file(selector);
        for (unsigned i = 0; i < size; i++)
            value[i] = next_byte();
        value[size] = 0;
        return !strcmp(value, stage) || !strcmp(value, "all");
    }
    return false;
}
