#include <string.h>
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
