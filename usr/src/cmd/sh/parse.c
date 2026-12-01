/* Adapted from Toybox sh. See LICENSE. */
#include "sh.h"
#include <string.h>

static bool name_char(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

static int path_reference(const char *text)
{
    if (starts_with(text, "${PATH}"))
        return 7;
    return starts_with(text, "$PATH") && !name_char(text[5]) ? 5 : 0;
}

int sh_word(const char **line, char **text, const char *limit, int *open_quote)
{
    const char *end = *line;
    while (blank(*end))
        end++;
    if (*end == '#')
        while (*end && *end != '\n')
            end++;

    int c = *end;
    if (!c || operator_char(c)) {
        if (c == '>' && end[1] == '>') {
            *line = end + 2;
            return APPEND;
        }
        *line = end + !!c;
        if (c == '^')
            return '|';
        return c == '\n' ? ';' : c;
    }

    int quote = 0;
    while (*end) {
        c = *end;
        if (quote) {
            if (c == quote) {
                quote = 0;
                end++;
                continue;
            }
        } else {
            if (blank(c) || operator_char(c))
                break;
            if (c == '\'' || c == '"') {
                quote = *end++;
                continue;
            }
        }

        if (c == '$' && quote != '\'' && !open_quote) {
            int ref = path_reference(end);
            if (ref) {
                const char *value = getpath();
                size_t len = strlen(value);
                if (len >= (size_t)(limit - *text))
                    return BAD;
                memcpy(*text, value, len);
                *text += len;
                end += ref;
                continue;
            }
        }
        if (*text == limit)
            return BAD;
        if (c == '\\' && quote != '\'') {
            int next = end[1];
            if (!next)
                return BAD;
            if (!quote || next == '"' || next == '\\' || next == '$' || next == '`')
                end++;
        }
        *(*text)++ = *end++;
    }
    if (*text == limit)
        return BAD;
    *(*text)++ = 0;
    *line = end;
    if (open_quote) {
        *open_quote = quote;
        return WORD;
    }
    return quote ? BAD : WORD;
}

/* Leave the line pointer at the next group of connected commands. */
int sh_pipeline(const char **line, struct command *commands, char *text, const char *limit)
{
    for (int count = 0; count < TASKS - 1; count++) {
        struct command *cmd = &commands[count];
        int token;
        for (;;) {
            char *arg = text;
            token = sh_word(line, &text, limit, 0);
            if (token == WORD) {
                if (cmd->argc == ARGS)
                    return -1;
                cmd->argv[cmd->argc++] = arg;
            } else if (token == '<' || token == '>' || token == APPEND) {
                if (sh_word(line, &text, limit, 0) != WORD)
                    return -1;
                if (token == '<') {
                    cmd->in = arg;
                } else {
                    cmd->out = arg;
                    cmd->mode = token == APPEND ? O_APPEND : O_WRITE;
                }
            } else {
                break;
            }
        }
        if (token == BAD || (!cmd->argc && (count || cmd->in || cmd->out || token == '|')))
            return -1;
        if (token != '|')
            return cmd->argc ? count + 1 : 0;
    }
    return -1;
}
