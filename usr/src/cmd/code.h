#ifndef JWNIX_CODE_H
#define JWNIX_CODE_H

#include <unix.h>

struct image {
    u8 bytes[FILE_BYTES];
    int len;
};

struct word {
    const char *start;
    size_t len;
};

void byte(struct image *out, u8 value);
void imm32(struct image *out, u32 value);
struct word identifier(const char **s);
bool same(struct word word, const char *name);
bool number(const char **s, u64 *value);
int character(const char **s);
int translate(int argc, char **argv, const char *(*generate)(const char *, struct image *));
int translate_file(const char *input, const char *output, const char *(*generate)(const char *, struct image *));

#endif
