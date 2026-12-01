/*
 * Toybox sh, adapted from toys/pending/sh.c at 369a4e0d and 39678e98.
 * Copyright (C) 2006, 2019 by Rob Landley <rob@landley.net>
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */
#include <string.h>
#include <unix.h>

#define PIPE_COMMANDS (TASKS - 2)

enum { WORD = 256, APPEND, BAD };

struct command {
    int argc;
    char *argv[ARGS + 1];
    const char *in, *out;
    int mode;
};

static bool blank(int c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

static bool operator_char(int c)
{
    return c == '\n' || c == ';' || c == '<' || c == '>' || c == '|' || c == '^';
}

static bool starts_with(const char *text, const char *prefix)
{
    while (*prefix)
        if (*text++ != *prefix++)
            return false;
    return true;
}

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

static int word(const char **line, char **text, const char *limit)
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

        if (c == '$' && quote != '\'') {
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
    return quote ? BAD : WORD;
}

/* Leave the line pointer at the next group of connected commands. */
static int parse(const char **line, struct command *commands, char *text, const char *limit)
{
    for (int count = 0; count < PIPE_COMMANDS; count++) {
        struct command *cmd = &commands[count];
        int token;
        for (;;) {
            char *arg = text;
            token = word(line, &text, limit);
            if (token == WORD) {
                if (cmd->argc == ARGS)
                    return -1;
                cmd->argv[cmd->argc++] = arg;
            } else if (token == '<' || token == '>' || token == APPEND) {
                if (word(line, &text, limit) != WORD)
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

int cd(int argc, char **argv)
{
    if (argc > 2)
        return error("cd", "one directory");
    const char *path = argc == 2 ? argv[1] : "/";
    return chdir(path) < 0 ? error(path, "cannot change directory") : 0;
}

static int redirect(int fd, const char *path, int mode)
{
    if (!path)
        return fd;
    if (fd > 2)
        close(fd);
    fd = open(path, mode);
    if (fd < 0)
        error(path, mode == O_READ ? "cannot open" : "cannot create");
    return fd;
}

static int run_pipeline(struct command *cmd, int count)
{
    if (count == 1 && !cmd->in && !cmd->out) {
        const char *assignment = cmd->argc == 1 ? cmd->argv[0] : 0;
        if (cmd->argc == 2 && !strcmp(cmd->argv[0], "export"))
            assignment = cmd->argv[1];
        if (assignment && starts_with(assignment, "PATH="))
            return setpath(assignment + 5) < 0 ? error("PATH", "too long") : 0;
    }
    int pids[PIPE_COMMANDS], launched = 0, in = 0, status = 0;
    for (int i = 0; i < count; i++, cmd++) {
        int ends[] = { 0, 1 };
        if (i + 1 < count && pipe(ends) < 0) {
            status = error("sh", "no room for pipe");
            break;
        }

        bool replace = !strcmp(cmd->argv[0], "exec");
        char **argv = cmd->argv + replace;
        in = redirect(in, cmd->in, O_READ);
        int out = in < 0 ? ends[1] : redirect(ends[1], cmd->out, cmd->mode);
        if (in < 0 || out < 0) {
            status = 1;
        } else if (!argv[0]) {
            status = error("exec", "command?");
        } else if (count == 1 && replace) {
            exec(argv[0], argv, in, out);
            status = 1;
        } else if (count == 1 && !strcmp(argv[0], "cd")) {
            status = cd(cmd->argc, argv);
        } else {
            int pid = spawn(argv, in, out);
            if (pid < 0)
                status = error("sh", "no room for task");
            else
                pids[launched++] = pid;
        }
        if (in > 2)
            close(in);
        if (out > 2)
            close(out);
        in = ends[0];
        if (status)
            break;
    }
    if (in > 2)
        close(in);

    if (status) {
        while (launched)
            cancel(pids[--launched]);
        return status;
    }
    for (int i = 0; i < launched; i++)
        status = wait(pids[i]);
    return status;
}

static int handle(const char *line)
{
    int status = 0;
    while (*line) {
        struct command commands[PIPE_COMMANDS] = {0};
        char text[ARG_BYTES];
        int count = parse(&line, commands, text, text + sizeof text);
        if (count < 0)
            return error("sh", "syntax");
        if (count)
            status = run_pipeline(commands, count);
    }
    return status;
}

static int read_line(int fd, char *line, bool *eof)
{
    int len = 0, n;
    char c;
    while ((n = read(fd, &c, 1)) == 1 && c != '\n')
        if (len < LINE_BYTES)
            line[len++] = c;
    *eof = n == 0;
    return n < 0 ? n : len;
}

int sh_main(int argc, char **argv)
{
    char line[LINE_BYTES];
    if (argc == 3 && !strcmp(argv[1], "-c")) {
        if (strlen(argv[2]) >= sizeof line)
            return error("sh", "line too long");
        return handle(argv[2]);
    }
    if (argc > 2 || (argc == 2 && !strcmp(argv[1], "-c")))
        return error("sh", "usage: sh [file] or sh -c command");

    int fd = argc == 2 ? open(argv[1], O_READ | O_CLOEXEC) : 0;
    if (fd < 0)
        return error(argv[1], "cannot open");
    bool prompt = istty(fd);
    int status = 0;
    for (;;) {
        if (prompt)
            print(2, "@ ");
        bool eof = false;
        int len = read_line(fd, line, &eof);
        if (prompt && (eof || len < 0))
            print(2, "\n");
        if (len < 0)
            status = error("sh", "read failed");
        else if (len == LINE_BYTES)
            status = error("sh", "line too long");
        else if (len) {
            line[len] = 0;
            status = handle(line);
        }
        if (eof || len < 0)
            break;
    }
    if (fd)
        close(fd);
    return status;
}
