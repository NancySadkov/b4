#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <unistd.h>

extern void (*__atexit[32])(void);
extern int __natexit;
extern void (*__stdioexit)(void);
void __fini(void);

int atexit(void (*f)(void))
{
    if (__natexit == 32)
        return -1;
    __atexit[__natexit++] = f;
    return 0;
}

void exit(int status)
{
    while (__natexit)
        __atexit[--__natexit]();
    __fini();
    if (__stdioexit)
        __stdioexit();
    _exit(status);
}

void abort(void)
{
    *(int *)0 = 0;      /* leaves a core image */
    _exit(127);
}

/* there is no environment in the first edition */
char *getenv(const char *name) { return 0; }

int abs(int n) { return n < 0 ? -n : n; }
long labs(long n) { return n < 0 ? -n : n; }

unsigned long long strtoull(const char *s, char **end, int base)
{
    const char *p = s, *q;
    unsigned long long v = 0, lim;
    int neg = 0, d, over = 0;

    while (isspace(*p))
        p++;
    if (*p == '-' || *p == '+')
        neg = *p++ == '-';
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] | 32) == 'x' && isxdigit(p[2]))
        p += 2, base = 16;
    else if (base == 0)
        base = *p == '0' ? 8 : 10;
    lim = ~0ULL / base;
    for (q = p;; p++) {
        d = isdigit(*p) ? *p - '0' : isalpha(*p) ? (*p | 32) - 'a' + 10 : 99;
        if (d >= base)
            break;
        if (v > lim || v * base > ~0ULL - d)
            over = 1;
        v = v * base + d;
    }
    if (end)
        *end = (char *)(p == q ? s : p);
    if (over)
        return errno = ERANGE, ~0ULL;
    return neg ? -v : v;
}

long long strtoll(const char *s, char **end, int base)
{
    return strtoull(s, end, base);
}

/* the same without 64 bit arithmetic, which most programs do not need */
unsigned long __strtoul(const char *, char **, int, int *);
unsigned long __strtoul(const char *s, char **end, int base, int *flag)
{
    const char *p = s, *q;
    unsigned v = 0, lim;
    int d;

    *flag = 0;
    while (isspace(*p))
        p++;
    if (*p == '-' || *p == '+')
        *flag = *p++ == '-';
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] | 32) == 'x' && isxdigit(p[2]))
        p += 2, base = 16;
    else if (base == 0)
        base = *p == '0' ? 8 : 10;
    lim = ~0u / base;
    for (q = p;; p++) {
        d = isdigit(*p) ? *p - '0' : isalpha(*p) ? (*p | 32) - 'a' + 10 : 99;
        if (d >= base)
            break;
        if (v > lim || v * base > ~0u - d)
            *flag |= 2;
        v = v * base + d;
    }
    if (end)
        *end = (char *)(p == q ? s : p);
    return v;
}

unsigned long strtoul(const char *s, char **end, int base)
{
    int f;
    unsigned v = __strtoul(s, end, base, &f);
    if (f & 2)
        return errno = ERANGE, ULONG_MAX;
    return f ? -v : v;
}

long strtol(const char *s, char **end, int base)
{
    int f;
    unsigned v = __strtoul(s, end, base, &f);
    if (f & 2 || v > (f & 1 ? 0x80000000 : 0x7fffffff))
        return errno = ERANGE, f & 1 ? LONG_MIN : LONG_MAX;
    return f ? -v : v;
}

int atoi(const char *s) { return strtol(s, 0, 10); }
long atol(const char *s) { return strtol(s, 0, 10); }

extern unsigned __seed;
void srand(unsigned s) { __seed = s; }
int rand(void)
{
    __seed = __seed * 1103515245 + 12345;
    return __seed >> 16 & 32767;
}

/* heapsort: no recursion, no bad cases */
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
    char *a = base, *t = alloca(size);
    size_t i, j, k;

    if (n < 2)
        return;
    for (k = n / 2, n--;;) {
        if (k)
            memcpy(t, a + --k * size, size);
        else {
            memcpy(t, a + n * size, size);
            memcpy(a + n * size, a, size);
            if (--n == 0) {
                memcpy(a, t, size);
                return;
            }
        }
        for (i = k; (j = 2 * i + 1) <= n; i = j) {
            if (j < n && cmp(a + j * size, a + (j + 1) * size) < 0)
                j++;
            if (cmp(t, a + j * size) >= 0)
                break;
            memcpy(a + i * size, a + j * size, size);
        }
        memcpy(a + i * size, t, size);
    }
}

void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *))
{
    const char *a = base;
    while (n) {
        const char *p = a + n / 2 * size;
        int c = cmp(key, p);
        if (!c)
            return (void *)p;
        if (c > 0)
            a = p + size, n = (n - 1) / 2;
        else
            n /= 2;
    }
    return 0;
}

int system(const char *cmd)
{
    char *argv[4];
    int pid, st;
    if ((pid = fork()) == 0) {
        argv[0] = "sh", argv[1] = "-c", argv[2] = (char *)cmd, argv[3] = 0;
        execv("/bin/sh", argv);
        _exit(127);
    }
    if (pid < 0)
        return -1;
    while (wait(&st) != pid)
        ;
    return st;
}
