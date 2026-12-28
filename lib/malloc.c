/* storage allocator: blocks of a power of two (and one and a half of it)
   on free lists; big ones are first looked for among the freed */
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

struct head { unsigned size; struct head *next; };   /* 8 bytes */

static struct head *list[64];
static char *cur, *top;
extern char _end[];

void *sbrk(int n)
{
    static char *b;
    char *p;
    if (!b)
        b = (char *)((unsigned)_end + 15 & -16);
    p = b;
    if (n && brk(b + n) < 0)
        return (void *)-1;
    b += n;
    return p;
}

static int class(unsigned n, unsigned *size)
{
    unsigned s = 16;
    int c = 0;
    for (;;) {
        if (n <= s) break;
        c++;
        if (n <= s + s / 2) { s += s / 2; break; }
        c++;
        s *= 2;
    }
    *size = s;
    return c;
}

void *malloc(size_t n)
{
    unsigned s, more;
    int c;
    struct head *h;

    if (n > 0x7ffff000)
        return errno = ENOMEM, (void *)0;
    c = class(n + 8, &s);
    if ((h = list[c]))
        list[c] = h->next;
    else {
        if (top - cur < s) {
            more = s + 16383 & -16384;
            if ((char *)sbrk(0) != top)
                cur = top = sbrk(0);
            if (sbrk(more) == (void *)-1)
                return errno = ENOMEM, (void *)0;
            top += more;
        }
        h = (struct head *)cur;
        cur += s;
        h->size = c << 24 | 0xa5a5;
    }
    return h + 1;
}

void free(void *p)
{
    struct head *h = p;
    unsigned c;
    if (!p)
        return;
    h--;
    c = h->size >> 24;
    if ((h->size & 0xffffff) != 0xa5a5 || c >= 64)
        return;
    h->next = list[c], list[c] = h;
}

void *realloc(void *p, size_t n)
{
    struct head *h = p;
    unsigned c, s;
    void *q;
    if (!p)
        return malloc(n);
    c = h[-1].size >> 24;
    s = (c & 1 ? 24 : 16) << c / 2;
    if (n + 8 <= s && n + 8 > s / 4)
        return p;
    if (!(q = malloc(n)))
        return 0;
    s -= 8;
    memcpy(q, p, n < s ? n : s);
    free(p);
    return q;
}

void *calloc(size_t n, size_t m)
{
    void *p = malloc(n * m);
    if (p)
        memset(p, 0, n * m);
    return p;
}
