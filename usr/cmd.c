#include <stdlib.h>
#include <unix.h>

int print(int fd, const char *s)
{
    int len = strlen(s);
    return write(fd, s, len) == len ? 0 : -1;
}

int error(const char *name, const char *message)
{
    print(2, name);
    print(2, ": ");
    print(2, message);
    print(2, "\n");
    return 1;
}

int echo(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if ((i > 1 && print(1, " ")) || print(1, argv[i]))
            return error("echo", "write failed");
    }
    return print(1, "\n") ? error("echo", "write failed") : 0;
}

static int cat_file(const char *path)
{
    int fd = !strcmp(path, "-") ? 0 : open(path, O_READ);
    if (fd < 0)
        return error(path, "cannot open");
    int status = 0;
    char buf[256];
    int n;
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        if (write(1, buf, n) != n) {
            status = error("cat", "write failed");
            break;
        }
    }
    if (fd)
        close(fd);
    return n < 0 ? error(path, "read failed") : status;
}

int cat(int argc, char **argv)
{
    if (argc == 1)
        return cat_file("-");
    int status = 0;
    for (int i = 1; i < argc; i++)
        status |= cat_file(argv[i]);
    return status;
}

int ls(int argc, char **argv)
{
    if (argc == 1) {
        char *args[] = { "ls", ".", 0 };
        return ls(2, args);
    }
    int status = 0;
    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_READ);
        if (fd < 0) {
            status = error(argv[i], "cannot open");
            continue;
        }
        struct dirent entry;
        int n = readdir(fd, &entry);
        if (n < 0) {
            if (print(1, argv[i]) || print(1, "\n"))
                status = error("ls", "write failed");
        }
        while (n > 0) {
            if (print(1, entry.name) || print(1, "\n")) {
                status = error("ls", "write failed");
                break;
            }
            n = readdir(fd, &entry);
        }
        close(fd);
    }
    return status;
}

int rm(int argc, char **argv)
{
    if (argc < 2)
        return error("rm", "file?");
    int status = 0;
    for (int i = 1; i < argc; i++)
        if (unlink(argv[i]) < 0)
            status = error(argv[i], "cannot remove");
    return status;
}

int makedir(int argc, char **argv)
{
    if (argc < 2)
        return error("mkdir", "directory?");
    int status = 0;
    for (int i = 1; i < argc; i++)
        if (mkdir(argv[i]) < 0)
            status = error(argv[i], "cannot create directory");
    return status;
}

int pwd(int argc, char **argv)
{
    if (argc != 1)
        return error(argv[0], "usage: pwd");
    char path[PATH_BYTES];
    if (getcwd(path, sizeof path) < 0)
        return error(argv[0], "cannot get directory");
    return print(1, path) || print(1, "\n") ? error(argv[0], "write failed") : 0;
}

int removedir(int argc, char **argv)
{
    if (argc < 2)
        return error(argv[0], "directory?");
    int status = 0;
    for (int i = 1; i < argc; i++)
        if (rmdir(argv[i]) < 0)
            status = error(argv[i], "cannot remove directory");
    return status;
}

int hostname(int argc, char **argv)
{
    if (argc != 1)
        return error(argv[0], "usage: hostname");
    return cat_file("/etc/hostname");
}

int clear(int argc, char **argv)
{
    if (argc != 1)
        return error(argv[0], "usage: clear");
    return ioctl(1, TTY_CLEAR, 0) < 0 ? error(argv[0], "needs a terminal") : 0;
}
