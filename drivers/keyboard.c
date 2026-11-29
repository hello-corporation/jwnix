#include <io.h>
#include <keyboard.h>

static const u8 lower[] = {
    0,  27, '1',  '2',  '3', '4', '5', '6',
    '7','8','9',  '0',  '-', '=', '\b','\t',
    'q','w','e',  'r',  't', 'y', 'u', 'i',
    'o','p','[',  ']', '\n', 0,  'a', 's',
    'd','f','g',  'h',  'j', 'k', 'l', ';',
    '\'','`', 0,  '\\', 'z', 'x', 'c', 'v',
    'b','n','m',  ',',  '.', '/', 0,   '*',
    0,  ' '
};

static const u8 upper[] = {
    0,  27, '!',  '@',  '#', '$', '%', '^',
    '&','*','(',  ')',  '_', '+', '\b','\t',
    'Q','W','E',  'R',  'T', 'Y', 'U', 'I',
    'O','P','{',  '}', '\n', 0,  'A', 'S',
    'D','F','G',  'H',  'J', 'K', 'L', ':',
    '"','~', 0,   '|',  'Z', 'X', 'C', 'V',
    'B','N','M',  '<',  '>', '?', 0,   '*',
    0,  ' '
};

int keyboard_getchar(void)
{
    static u8 shifts;
    static bool ctrl, extended;
    u8 status = inb(0x64);
    if (status == 0xff || !(status & 1))
        return 0;
    u8 scan = inb(0x60);
    if (status & 0xe0)
        return 0;
    if (scan == 0xe0) {
        extended = true;
        return 0;
    }

    bool down = !(scan & 0x80);
    u8 key = scan & 0x7f;
    if (key == 0x1d)
        ctrl = down;
    if (extended) {
        extended = false;
        return 0;
    }
    if (key == 0x2a || key == 0x36) {
        u8 bit = key == 0x2a ? 1 : 2;
        shifts = down ? shifts | bit : shifts & ~bit;
    }
    if (!down || key >= sizeof lower)
        return 0;
    if (ctrl)
        return lower[key] == 'd' ? 4 : 0;
    return shifts ? upper[key] : lower[key];
}
