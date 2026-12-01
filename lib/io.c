#include <string.h>
#include <unix.h>

int read_up_to(int fd, void *data, int count)
{
    u8 *bytes = data;
    int used = 0;
    while (used < count) {
        int n = read(fd, bytes + used, count - used);
        if (n < 0)
            return -1;
        if (!n)
            break;
        used += n;
    }
    return used;
}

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
