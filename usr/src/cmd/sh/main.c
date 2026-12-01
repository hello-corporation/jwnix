/* Adapted from Toybox sh. See LICENSE. */
#include "sh.h"
#include <commands.h>
#include <string.h>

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
        int count = sh_pipeline(&line, commands, text, text + sizeof text);
        if (count < 0)
            return error("sh", "syntax");
        if (count)
            status = run_pipeline(commands, count);
    }
    return status;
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
            len = sh_complete(fd, line, len);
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
