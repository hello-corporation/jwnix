#include <keyboard.h>
#include <io.h>

struct keyboard kbd;

unsigned char lowerkeys[] = {
    NUL,  ESC,  '1',  '2',  '3',  '4',  '5',  '6', /* 0x00 - 0x07 */
    '7',  '8',  '9',  '0',  '-',  '=',  BS,   TAB, /* 0x08 - 0x0f */
    'q',  'w',  'e',  'r',  't',  'y',  'u',  'i', /* 0x10 - 0x17 */
    'o',  'p',  '[',  ']',  LF,   CTRL, 'a',  's', /* 0x18 - 0x1f */
    'd',  'f',  'g',  'h',  'j',  'k',  'l',  ';', /* 0x20 - 0x27 */
    '\'', '`',  LSHIFT,'\\','z',  'x',  'c',  'v', /* 0x28 - 0x2f */
    'b',  'n',  'm',  ',',  '.',  '/',  'X',  'X', /* 0x30 - 0x37 */
    'X',  ' ',  'X',  'X',  'X',  'X',  'X',  'X', /* 0x38 - 0x3f */
};

unsigned char upperkeys[] = {
    NUL,  ESC,  '!',  '@',  '#',  '$',  '%',  '^', /* 0x00 - 0x07 */
    '&',  '*',  '(',  ')',  '_',  '+',  BS,   TAB, /* 0x08 - 0x0f */
    'Q',  'W',  'E',  'R',  'T',  'Y',  'U',  'I', /* 0x10 - 0x17 */
    'O',  'P',  '{',  '}',  LF,   CTRL, 'A',  'S', /* 0x18 - 0x1f */
    'D',  'F',  'G',  'H',  'J',  'K',  'L',  ':', /* 0x20 - 0x27 */
    '"',  '~',  LSHIFT,'|', 'Z',  'X',  'C',  'V', /* 0x28 - 0x2f */
    'B',  'N',  'M',  '<',  '>',  '?',  'X',  'X', /* 0x30 - 0x37 */
    'X',  ' ',  'X',  'X',  'X',  'X',  'X',  'X', /* 0x38 - 0x3f */
};

unsigned char keyboard_getkey(void)
{
    u8 status = inb(0x64);
    if (!(status & 1))
        return RESTING;

    u8 code = inb(0x60);
    return (status & 0xe0) ? RESTING : code;
}


unsigned char keyboard_upper(unsigned char c)
{
    return c < sizeof(upperkeys) ? upperkeys[c] : NUL;
}

unsigned char keyboard_lower(unsigned char c)
{
    return c < sizeof(lowerkeys) ? lowerkeys[c] : NUL;
}
