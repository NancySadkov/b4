#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>

size_t strlen(const char *s)
{
    const char *p = s;
    while (*p)
        p++;
    return p - s;
}

char *strcpy(char *d, const char *s)
{
    return memcpy(d, s, strlen(s) + 1);
}

char *strncpy(char *d, const char *s, size_t n)
{
    char *p = d;
    while (n && *s)
        *p++ = *s++, n--;
    while (n--)
        *p++ = 0;
    return d;
}

char *strcat(char *d, const char *s)
{
    strcpy(d + strlen(d), s);
    return d;
}

char *strncat(char *d, const char *s, size_t n)
{
    char *p = d + strlen(d);
    while (n-- && *s)
        *p++ = *s++;
    *p = 0;
    return d;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *(unsigned char *)a - *(unsigned char *)b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    while (n && *a && *a == *b)
        a++, b++, n--;
    return n ? *(unsigned char *)a - *(unsigned char *)b : 0;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *p = a, *q = b;
    for (; n--; p++, q++)
        if (*p != *q)
            return *p - *q;
    return 0;
}

void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *p = s;
    for (; n--; p++)
        if (*p == (unsigned char)c)
            return (void *)p;
    return 0;
}

char *strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c)
            return (char *)s;
        if (!*s)
            return 0;
    }
}

char *strrchr(const char *s, int c)
{
    const char *r = 0;
    do
        if (*s == (char)c)
            r = s;
    while (*s++);
    return (char *)r;
}

size_t strcspn(const char *s, const char *t)
{
    size_t n = 0;
    while (s[n] && !strchr(t, s[n]))
        n++;
    return n;
}

size_t strspn(const char *s, const char *t)
{
    size_t n = 0;
    while (s[n] && strchr(t, s[n]))
        n++;
    return n;
}

char *strpbrk(const char *s, const char *t)
{
    s += strcspn(s, t);
    return *s ? (char *)s : 0;
}

char *strstr(const char *s, const char *t)
{
    size_t n = strlen(t);
    for (; *s; s++)
        if (!strncmp(s, t, n))
            return (char *)s;
    return n ? 0 : (char *)s;
}

char *strtok(char *s, const char *t)
{
    static char *next;
    if (!s)
        s = next;
    if (!s || !*(s += strspn(s, t)))
        return next = 0;
    next = s + strcspn(s, t);
    if (*next)
        *next++ = 0;
    return s;
}

char *strdup(const char *s)
{
    char *p = malloc(strlen(s) + 1);
    return p ? strcpy(p, s) : 0;
}

int strcasecmp(const char *a, const char *b)
{
    while (*a && tolower(*a) == tolower(*b))
        a++, b++;
    return tolower(*a) - tolower(*b);
}

char *strerror(int e)
{
    static char *const msg[] = {
        "No error", "Not owner", "No such file or directory", "No such process",
        "Interrupted", "I/O error", "No such device", "Arg list too long",
        "Exec format error", "Bad file number", "No children", "No more processes",
        "Not enough core", "Permission denied", "Bad address", "Block device required",
        "Busy", "File exists", "Cross-device link", "No such device",
        "Not a directory", "Is a directory", "Invalid argument", "File table overflow",
        "Too many open files", "Not a typewriter", "Text file busy", "File too large",
        "No space left on device" };
    return (unsigned)e < sizeof msg / sizeof *msg ? msg[e] : "Unknown error";
}
