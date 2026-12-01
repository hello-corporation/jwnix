#ifndef JWNIX_SH_H
#define JWNIX_SH_H

#include <unix.h>

#define LINE_BYTES 512
#define ARGS 16

enum { WORD = 256, APPEND, BAD };

struct command {
    int argc;
    char *argv[ARGS + 1];
    const char *in, *out;
    int mode;
};

static inline bool blank(int c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static inline bool operator_char(int c)
{
    return c == '\n' || c == ';' || c == '<' || c == '>' || c == '|' || c == '^';
}

static inline bool starts_with(const char *text, const char *prefix)
{
    while (*prefix)
        if (*text++ != *prefix++)
            return false;
    return true;
}

int sh_word(const char **line, char **text, const char *limit, int *open_quote);
int sh_pipeline(const char **line, struct command *commands, char *text, const char *limit);
int sh_complete(int tty, char *line, int len);

#endif
