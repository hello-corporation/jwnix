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

int cat(int argc, char **argv)
{
    if (argc == 1) {
        char *args[] = { "cat", "-", 0 };
        return cat(2, args);
    }
    int status = 0;
    for (int i = 1; i < argc; i++) {
        int fd = !strcmp(argv[i], "-") ? 0 : open(argv[i], O_READ);
        if (fd < 0) {
            status = error(argv[i], "cannot open");
            continue;
        }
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
        if (n < 0)
            status = error(argv[i], "read failed");
    }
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
        char name[NAME_BYTES];
        int n = readdir(fd, name);
        if (n < 0) {
            if (print(1, argv[i]) || print(1, "\n"))
                status = error("ls", "write failed");
        }
        while (n > 0) {
            if (print(1, name) || print(1, "\n")) {
                status = error("ls", "write failed");
                break;
            }
            n = readdir(fd, name);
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
