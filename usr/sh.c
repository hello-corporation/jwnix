/*
 * A small Thompson-style shell. The PDP-7 command loop and redirection are
 * described in D. M. Ritchie's The Evolution of the Unix Time-sharing System.
 * The fifth-edition sh(I) describes the later infix pipe and list syntax.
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
    bool append;
};

static int word(const char **line, char **text, char **arg)
{
    const char *p = *line;
    while (*p == ' ' || *p == '\t')
        p++;
    int c = *p;
    if (!c || c == '\n' || c == ';' || c == '<' || c == '>' || c == '|' || c == '^') {
        if (c)
            p++;
        if (c == '>' && *p == '>') {
            c = APPEND;
            p++;
        }
        *line = p;
        return c == '^' ? '|' : c == '\n' ? ';' : c;
    }

    char *out = *text;
    *arg = out;
    int quote = 0;
    while ((c = *p)) {
        if (!quote && (c == ' ' || c == '\t' || c == '\n' || c == ';' ||
                       c == '<' || c == '>' || c == '|' || c == '^'))
            break;
        p++;
        if (quote == c) {
            quote = 0;
        } else if (!quote && (c == '\'' || c == '"')) {
            quote = c;
        } else if (c == '\\' && quote != '\'') {
            if (!*p)
                return BAD;
            *out++ = *p++;
        } else {
            *out++ = c;
        }
    }
    *out++ = 0;
    *text = out;
    *line = p;
    return quote ? BAD : WORD;
}

/* Parse a pipeline, leaving the line pointer at the next list element. */
static int syntax(const char **line, struct command *commands, char *text)
{
    int count = 0;
    for (;;) {
        struct command *cmd = &commands[count];
        *cmd = (struct command){0};
        int token;
        char *arg;
        for (;;) {
            token = word(line, &text, &arg);
            if (token == WORD) {
                if (cmd->argc == ARGS)
                    return -1;
                cmd->argv[cmd->argc++] = arg;
            } else if (token == '<' || token == '>' || token == APPEND) {
                if (word(line, &text, &arg) != WORD)
                    return -1;
                if (token == '<') {
                    cmd->in = arg;
                } else {
                    cmd->out = arg;
                    cmd->append = token == APPEND;
                }
            } else {
                break;
            }
        }
        if (token == BAD || (!cmd->argc && (count || cmd->in || cmd->out || token == '|')))
            return -1;
        if (token != '|')
            return count + !!cmd->argc;
        if (++count == TASKS - 1)
            return -1;
    }
}

int cd(int argc, char **argv)
{
    if (argc > 2)
        return error("cd", "one directory");
    const char *path = argc == 2 ? argv[1] : "/";
    return chdir(path) < 0 ? error(path, "cannot change directory") : 0;
}

static int execute(struct command *commands, int count)
{
    struct command *first = &commands[0], *last = &commands[count - 1];
    int in = 0, out = 1;
    if (first->in) {
        in = open(first->in, O_READ);
        if (in < 0)
            return error(first->in, "cannot open");
    }
    if (last->out) {
        out = open(last->out, last->append ? O_APPEND : O_WRITE);
        if (out < 0) {
            if (in != 0)
                close(in);
            return error(last->out, "cannot create");
        }
    }

    if (count == 1 && (!strcmp(first->argv[0], "cd") || !strcmp(first->argv[0], "chdir"))) {
        if (in != 0)
            close(in);
        if (out != 1)
            close(out);
        return cd(first->argc, first->argv);
    }

    int pids[TASKS - 1], launched = 0;
    for (int i = 0; i < count; i++) {
        bool more = i + 1 < count;
        int ends[] = { 0, out };
        if (more && pipe(ends) < 0)
            break;
        int pid = spawn(commands[i].argc, commands[i].argv, in, ends[1]);
        if (more)
            close(ends[1]);
        if (in != 0)
            close(in);
        in = ends[0];
        if (pid < 0)
            break;
        pids[launched++] = pid;
    }
    if (in != 0)
        close(in);
    if (out != 1)
        close(out);

    if (launched != count) {
        for (int i = 0; i < launched; i++)
            cancel(pids[i]);
        return error("sh", "no room for pipeline");
    }
    int status = 0;
    for (int i = 0; i < count; i++)
        status = wait(pids[i]);
    return status;
}

static int command_line(const char *next)
{
    int status = 0;
    while (*next) {
        struct command commands[TASKS - 1];
        char text[LINE_BYTES];
        int count = syntax(&next, commands, text);
        if (count < 0)
            return error("sh", "syntax");
        if (count)
            status = execute(commands, count);
    }
    return status;
}

int sh(int argc, char **argv)
{
    char line[LINE_BYTES];
    if (argc == 3 && !strcmp(argv[1], "-c")) {
        size_t len = strlen(argv[2]);
        if (len >= sizeof line)
            return error("sh", "line too long");
        return command_line(argv[2]);
    }
    if (argc > 2)
        return error("sh", "usage: sh [file] or sh -c command");

    int fd = argc == 2 ? open(argv[1], O_READ) : 0;
    if (fd < 0)
        return error(argv[1], "cannot open");
    bool prompt = istty(fd);
    int status = 0;
    for (;;) {
        if (prompt)
            print(2, "@ ");
        int len = 0, n;
        char c;
        while ((n = read(fd, &c, 1)) == 1 && c != '\n') {
            if (len < LINE_BYTES - 1)
                line[len] = c;
            len++;
        }
        if (len >= LINE_BYTES)
            status = error("sh", "line too long");
        else if (len) {
            line[len] = 0;
            status = command_line(line);
        }
        if (n <= 0) {
            if (prompt)
                print(2, "\n");
            if (n < 0)
                status = error("sh", "read failed");
            break;
        }
    }
    if (fd)
        close(fd);
    return status;
}
