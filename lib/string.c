#include <stdint.h>
#include <string.h>
#include <unix.h>

void *memcpy(void *dst, const void *src, size_t count)
{
    u8 *out = dst;
    const u8 *in = src;
    while (count--)
        *out++ = *in++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t count)
{
    u8 *out = dst;
    const u8 *in = src;
    if ((uintptr_t)out <= (uintptr_t)in) {
        while (count--)
            *out++ = *in++;
    } else {
        while (count) {
            count--;
            out[count] = in[count];
        }
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t count)
{
    const u8 *p = a, *q = b;
    for (size_t i = 0; i < count; i++)
        if (p[i] != q[i])
            return p[i] - q[i];
    return 0;
}

size_t strlen(const char *str)
{
    const char *end = str;
    while (*end)
        end++;
    return end - str;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (u8)*a - (u8)*b;
}
