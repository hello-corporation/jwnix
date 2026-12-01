#include "code.h"
#include <string.h>

void byte(struct image *out, u8 value)
{
    if (out->len < FILE_BYTES)
        out->bytes[out->len] = value;
    out->len++;
}

void imm32(struct image *out, u32 value)
{
    for (int i = 0; i < 4; i++) {
        byte(out, value);
        value >>= 8;
    }
}

static bool letter(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

struct word identifier(const char **s)
{
    const char *start = *s;
    if (letter(**s)) {
        do {
            (*s)++;
        } while (letter(**s) || (**s >= '0' && **s <= '9'));
    }
    return (struct word){ start, *s - start };
}

bool same(struct word word, const char *name)
{
    return word.len == strlen(name) && !memcmp(word.start, name, word.len);
}

bool number(const char **s, u64 *value)
{
    const char *p = *s;
    unsigned base = 10;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        base = 16;
        p += 2;
    }
    const char *start = p;
    u64 n = 0;
    for (;;) {
        unsigned d;
        if (*p >= '0' && *p <= '9')
            d = *p - '0';
        else if ((*p | 32) >= 'a' && (*p | 32) <= 'f')
            d = (*p | 32) - 'a' + 10;
        else
            break;
        if (d >= base)
            break;
        if (n > (~0ull - d) / base)
            return false;
        n = n * base + d;
        p++;
    }
    if (p == start)
        return false;
    *s = p;
    *value = n;
    return true;
}

/* Read one character inside a string or character literal. */
int character(const char **s)
{
    int c = (u8)**s;
    if (!c || c == '\n' || c == '\r')
        return -1;
    (*s)++;
    if (c != '\\')
        return c;
    c = **s;
    if (!c)
        return -1;
    (*s)++;
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case '0': return 0;
    case '\\': case '\'': case '"': return c;
    default: return -1;
    }
}

int translate_file(const char *input, const char *output, const char *(*generate)(const char *, struct image *))
{
    int fd = !strcmp(input, "-") ? 0 : open(input, O_READ);
    if (fd < 0)
        return error(input, "cannot open");
    char source[4097];
    int size = 0, n = 0;
    while (size < (int)sizeof source &&
           (n = read(fd, source + size, sizeof source - size)) > 0)
        size += n;
    if (fd)
        close(fd);
    if (n < 0)
        return error(input, "read failed");
    if (size == sizeof source)
        return error(input, "source too long");
    for (int i = 0; i < size; i++)
        if (!source[i])
            return error(input, "expected text");
    source[size] = 0;

    struct image out;
    out.len = AOUT_HEADER;
    memcpy(out.bytes, AOUT, AOUT_HEADER);
    const char *problem = generate(source, &out);
    if (problem)
        return error(input, problem);
    if (out.len > FILE_BYTES)
        return error(input, "program too large");

    fd = open(output, O_WRITE);
    if (fd < 0)
        return error(output, "cannot create");
    n = write(fd, out.bytes, out.len);
    close(fd);
    return n == out.len ? 0 : error(output, "write failed");
}

int translate(int argc, char **argv, const char *(*generate)(const char *, struct image *))
{
    const char *input = 0, *output = "a.out";
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o")) {
            if (++i == argc)
                goto usage;
            output = argv[i];
        } else if (input) {
            goto usage;
        } else {
            input = argv[i];
        }
    }
    if (input)
        return translate_file(input, output, generate);

usage:
    return error(argv[0], "usage: [-o output] source");
}
