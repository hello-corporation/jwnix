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
#include <stdlib.h>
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

static int parse_word(const char **line, char **text, const char *limit, int *open_quote)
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
static int parse_pipeline(const char **line, struct command *commands, char *text, const char *limit)
{
    for (int count = 0; count < TASKS - 1; count++) {
        struct command *cmd = &commands[count];
        int token;
        for (;;) {
            char *arg = text;
            token = parse_word(line, &text, limit, 0);
            if (token == WORD) {
                if (cmd->argc == ARGS)
                    return -1;
                cmd->argv[cmd->argc++] = arg;
            } else if (token == '<' || token == '>' || token == APPEND) {
                if (parse_word(line, &text, limit, 0) != WORD)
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
    int pids[TASKS - 1], launched = 0, in = 0, status = 0;
    for (int i = 0; i < count; i++, cmd++) {
        int ends[] = { 0, 1 };
        if (i + 1 < count && pipe(ends) < 0) {
            status = error("sh", "no room for pipe");
            break;
        }

        in = redirect(in, cmd->in, O_READ);
        int out = in < 0 ? ends[1] : redirect(ends[1], cmd->out, cmd->mode);
        if (in < 0 || out < 0) {
            status = 1;
        } else if (count == 1 && (!strcmp(cmd->argv[0], "cd") || !strcmp(cmd->argv[0], "chdir"))) {
            status = cd(cmd->argc, cmd->argv);
        } else {
            int pid = spawn(cmd->argc, cmd->argv, in, out);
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
        struct command commands[TASKS - 1] = {0};
        char text[LINE_BYTES + PATH_BYTES];
        int count = parse_pipeline(&line, commands, text, text + sizeof text);
        if (count < 0)
            return error("sh", "syntax");
        if (count)
            status = run_pipeline(commands, count);
    }
    return status;
}

static bool next_match(int fd, struct dirent *entry, const char *prefix, size_t len, bool dirs)
{
    while (readdir(fd, entry) > 0) {
        if (dirs && entry->type != T_DIRECTORY)
            continue;
        if (entry->name[0] == '.' && *prefix != '.')
            continue;
        if (strlen(entry->name) >= len && !memcmp(entry->name, prefix, len))
            return true;
    }
    return false;
}

static int append_completion(int tty, char *line, int len, const char *suffix, int quote, int type)
{
    char escaped[4 * NAME_BYTES + 2];
    char *out = escaped;
    for (; *suffix; suffix++) {
        char c = *suffix;
        if (quote == '\'' && c == '\'') {
            *out++ = '\'';
            *out++ = '\\';
            *out++ = '\'';
        } else if ((quote == '"' && (c == '"' || c == '\\')) ||
                   (!quote && (blank(c) || operator_char(c) || c == '\'' ||
                               c == '"' || c == '\\' || c == '#'))) {
            *out++ = '\\';
        }
        *out++ = c;
    }
    if (type == T_DIRECTORY) {
        *out++ = '/';
    } else if (type) {
        if (quote)
            *out++ = quote;
        *out++ = ' ';
    }
    int n = out - escaped;
    if (n <= LINE_BYTES - 1 - len) {
        memcpy(line + len, escaped, n);
        len += n;
        line[len] = 0;
        write(tty, escaped, n);
    }
    return len;
}

static int complete(int tty, char *line, int len)
{
    char prefix[LINE_BYTES], path[LINE_BYTES];
    const char *next = line;
    bool command = true, redirect = false, dirs = false;
    int quote = 0;
    for (;;) {
        while (blank(*next))
            next++;
        if (!*next) {
            prefix[0] = 0;
            break;
        }
        if (*next == '#')
            return len;
        char *out = prefix;
        int token = parse_word(&next, &out, prefix + sizeof prefix, &quote);
        if (token == BAD)
            return len;
        if (token == WORD && !*next)
            break;
        quote = 0;
        if (token == WORD) {
            if (redirect) {
                redirect = false;
            } else if (command) {
                dirs = !strcmp(prefix, "cd") || !strcmp(prefix, "chdir");
                command = false;
            }
        } else if (token == '<' || token == '>' || token == APPEND) {
            redirect = true;
        } else {
            command = true;
            redirect = dirs = false;
        }
    }

    char *base = prefix;
    for (char *p = prefix; *p; p++)
        if (*p == '/')
            base = p + 1;
    size_t n = strlen(base);
    if (n >= NAME_BYTES)
        return len;
    bool search_path = command && !redirect && base == prefix;
    const char *dir = ".";
    if (base != prefix) {
        memcpy(path, prefix, base - prefix);
        path[base - prefix] = 0;
        dir = path;
    }
    dirs = dirs && !redirect;

    struct dirent entry, matches[INODES];
    char common[NAME_BYTES];
    int count = 0;
    const char *next_dir = getpath();
    char path_dir[PATH_BYTES];
    while (!search_path || nextpath(&next_dir, path_dir)) {
        if (search_path)
            dir = path_dir;
        int fd = open(dir, O_READ);
        while (next_match(fd, &entry, base, n, dirs)) {
            if (command && !redirect &&
                (search_path || entry.type != T_DIRECTORY) &&
                !command_at(dir, entry.name))
                continue;
            int index = 0;
            while (index < count && strcmp(matches[index].name, entry.name))
                index++;
            if (index < count)
                continue;
            if (!count) {
                memcpy(common, entry.name, strlen(entry.name) + 1);
            } else {
                size_t i = n;
                while (common[i] && common[i] == entry.name[i])
                    i++;
                common[i] = 0;
            }
            matches[count++] = entry;
        }
        close(fd);
        if (!search_path)
            break;
    }
    if (!count)
        return len;
    if (count == 1 || common[n])
        return append_completion(tty, line, len, common + n, quote, count == 1 ? matches[0].type : 0);

    print(tty, "\n");
    for (int i = 0; i < count; i++) {
        print(tty, matches[i].name);
        print(tty, matches[i].type == T_DIRECTORY ? "/  " : "  ");
    }
    print(tty, "\n@ ");
    print(tty, line);
    return len;
}

static int interactive_line(int fd, char *line, bool *eof)
{
    int len = 0;
    line[0] = 0;
    for (;;) {
        int c = ioctl(fd, TTY_KEY, 0);
        if (c < 0)
            return -1;
        if (c == 4) {
            print(fd, "\n");
            *eof = true;
            return len;
        }
        if (c == 3) {
            print(fd, "^C\n");
            return 0;
        }
        if (c == '\r' || c == '\n') {
            print(fd, "\n");
            return len;
        }
        if (c == 12) {
            ioctl(fd, TTY_CLEAR, 0);
            print(fd, "@ ");
            print(fd, line);
        } else if (c == '\b' || c == 127 || c == 21) {
            int end = c == 21 ? 0 : len > 0 ? len - 1 : 0;
            while (len > end) {
                line[--len] = 0;
                print(fd, "\b");
            }
        } else if (c == '\t') {
            len = complete(fd, line, len);
        } else if (c >= ' ' && c <= '~' && len < LINE_BYTES - 1) {
            line[len++] = c;
            line[len] = 0;
            write(fd, line + len - 1, 1);
        }
    }
}

static int script_line(int fd, char *line, bool *eof)
{
    int len = 0, n;
    char c;
    while ((n = read(fd, &c, 1)) == 1 && c != '\n')
        if (len < LINE_BYTES)
            line[len++] = c;
    *eof = n == 0;
    return n < 0 ? n : len;
}

void sh_load_path(void)
{
    char path[PATH_BYTES] = "", line[LINE_BYTES];
    int fd = open("/etc/path", O_READ);
    if (fd < 0) {
        setpath("/bin");
        return;
    }
    size_t used = 0;
    bool eof = false, valid = true;
    while (!eof) {
        int len = script_line(fd, line, &eof);
        if (!len || (len > 0 && line[0] == '#'))
            continue;
        if (len < 0 || len == LINE_BYTES || line[0] != '/' ||
            used + (used != 0) + len >= sizeof path) {
            valid = false;
            break;
        }
        for (int i = 0; i < len; i++)
            if (!line[i] || line[i] == ':')
                valid = false;
        if (!valid)
            break;
        if (used)
            path[used++] = ':';
        memcpy(path + used, line, len);
        used += len;
    }
    close(fd);
    if (!valid) {
        error("/etc/path", "expected one absolute directory per line");
        setpath("/bin");
    } else {
        path[used] = 0;
        setpath(path);
    }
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

    int fd = argc == 2 ? open(argv[1], O_READ) : 0;
    if (fd < 0)
        return error(argv[1], "cannot open");
    bool prompt = istty(fd);
    int status = 0;
    for (;;) {
        if (prompt)
            print(fd, "@ ");
        bool eof = false;
        int len = prompt ? interactive_line(fd, line, &eof) : script_line(fd, line, &eof);
        if (len < 0)
            status = error("sh", "read failed");
        else if (len == LINE_BYTES)
            status = error("sh", "line too long");
        else if (len) {
            line[len] = 0;
            status = handle(line);
        }
        if (eof || len < 0) {
            if (prompt && len < 0)
                print(fd, "\n");
            break;
        }
    }
    if (fd)
        close(fd);
    return status;
}
