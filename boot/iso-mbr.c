#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define BLOCK 2048

static unsigned le(const unsigned char *p, int count)
{
    unsigned value = 0;
    while (count)
        value = (value << 8) | p[--count];
    return value;
}

int main(int argc, char **argv)
{
    FILE *iso = argc == 2 ? fopen(argv[1], "r+b") : NULL;
    unsigned char block[BLOCK];
    if (!iso || fseek(iso, 17 * BLOCK, SEEK_SET) ||
        fread(block, 1, BLOCK, iso) != BLOCK ||
        memcmp(block, "\0CD001\1EL TORITO SPECIFICATION", 30))
        goto error;

    unsigned catalog = le(block + 71, 4);
    if (fseek(iso, (long)catalog * BLOCK, SEEK_SET) ||
        fread(block, 1, BLOCK, iso) != BLOCK ||
        memcmp(block + 64, "\x91\xef\1\0", 4) ||
        memcmp(block + 96, "\x88\0", 2))
        goto error;

    unsigned sectors = le(block + 102, 2);
    unsigned lba = le(block + 104, 4);
    if (!lba || lba > UINT32_MAX / 4 || !sectors || fseek(iso, 0, SEEK_END) ||
        ftell(iso) < (long)lba * BLOCK + (long)sectors * 512)
        goto error;

    static const unsigned char empty_mbr[66] = { [64] = 0x55, [65] = 0xaa };
    if (fseek(iso, 446, SEEK_SET) || fread(block, 1, 66, iso) != 66 ||
        memcmp(block, empty_mbr, sizeof empty_mbr))
        goto error;

    unsigned start = lba * 4;
    unsigned char part[16] = {0, 0xfe, 0xff, 0xff, 0xef, 0xfe, 0xff, 0xff};
    for (int i = 0; i < 4; i++) {
        part[8 + i] = start >> (8 * i);
        part[12 + i] = sectors >> (8 * i);
    }
    if (fseek(iso, 446, SEEK_SET) || fwrite(part, 1, sizeof part, iso) != sizeof part)
        goto error;
    return fclose(iso) != 0;

error:
    fputs("Cannot write EFI partition to the ISO MBR\n", stderr);
    return 1;
}
