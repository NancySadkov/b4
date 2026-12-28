#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>

enum { CANR = 1, CANW = 2, LINEB = 4, NOBUF = 010, ISEOF = 020, ISERR = 040,
       WRITING = 0100, MYBUF = 0200, OPEN = 0400, SETUP = 01000 };

extern void (*__stdioexit)(void);
extern FILE *__files;
void __fsetup(FILE *), __fcleanup(void);
int __fput(FILE *, const unsigned char *, int), __flushw(FILE *), __fill(FILE *), __startw(FILE *);
int __fmode(const char *);
FILE *__openfd(FILE *, int, int);

void __fsetup(FILE *f)
{
    if (f->flag & SETUP)
        return;
    f->flag |= SETUP;
    __stdioexit = __fcleanup;
    if (!f->base && !(f->flag & NOBUF)) {
        f->size = f->fd <= 2 ? BUFSIZ : 4096;
        if ((f->base = malloc(f->size)))
            f->flag |= MYBUF;
        else
            f->flag |= NOBUF;
        if (f->fd == 1 && isatty(1))
            f->flag |= LINEB;
    }
}

int __fput(FILE *f, const unsigned char *p, int n)
{
    int k;
    while (n > 0) {
        if ((k = write(f->fd, p, n)) <= 0) {
            f->flag |= ISERR;
            return -1;
        }
        p += k, n -= k;
    }
    return 0;
}

int __flushw(FILE *f)
{
    int n, r = 0;
    if (f->flag & WRITING) {
        n = f->ptr - f->base;
        f->ptr = f->base, f->cnt = 0;
        f->flag &= ~WRITING;
        r = __fput(f, f->base, n);
    }
    return r;
}

int fflush(FILE *f)
{
    int r = 0;
    if (f)
        return __flushw(f);
    for (f = __files; f; f = f->next)
        r |= __flushw(f);
    return r;
}

void __fcleanup(void) { fflush(0); }

int __fill(FILE *f)
{
    unsigned char c;
    int n;
    __fsetup(f);
    if (!(f->flag & CANR)) {
        f->flag |= ISERR;
        return EOF;
    }
    if (f->flag & WRITING)
        __flushw(f);
    if (f->flag & ISEOF)
        return EOF;
    if (f->fd == 0)
        fflush(stdout);
    if (f->flag & NOBUF)
        n = read(f->fd, &c, 1);
    else
        n = read(f->fd, f->base, f->size);
    if (n <= 0) {
        f->flag |= n ? ISERR : ISEOF;
        f->cnt = 0;
        return EOF;
    }
    if (f->flag & NOBUF)
        return c;
    f->ptr = f->base;
    f->cnt = n - 1;
    return *f->ptr++;
}

int fgetc(FILE *f)
{
    if (f->cnt > 0 && !(f->flag & WRITING))
        return f->cnt--, *f->ptr++;
    return __fill(f);
}

int __startw(FILE *f)
{
    __fsetup(f);
    if (!(f->flag & CANW)) {
        f->flag |= ISERR;
        return -1;
    }
    if (!(f->flag & (WRITING | NOBUF))) {
        if (f->cnt > 0)
            lseek(f->fd, -f->cnt, 1);
        f->ptr = f->base, f->cnt = f->size;
        f->flag |= WRITING;
    }
    return 0;
}

int fputc(int c, FILE *f)
{
    unsigned char b = c;
    if (!(f->flag & WRITING) && __startw(f))
        return EOF;
    if (f->flag & NOBUF)
        return __fput(f, &b, 1) ? EOF : b;
    *f->ptr++ = c;
    if (--f->cnt <= 0 || c == '\n' && f->flag & LINEB)
        if (__flushw(f))
            return EOF;
    return b;
}

size_t fwrite(const void *p, size_t size, size_t n, FILE *f)
{
    const char *s = p, *e = s + size * n;
    int k;
    if (s == e || __startw(f))
        return 0;
    if (f->flag & NOBUF)
        return __fput(f, p, e - s) ? 0 : n;
    while (s < e) {
        if (__startw(f))
            return 0;
        k = e - s < f->cnt ? e - s : f->cnt;
        memcpy(f->ptr, s, k);
        s += k, f->ptr += k, f->cnt -= k;
        if (f->cnt == 0 && __flushw(f))
            return 0;
    }
    if (f->flag & LINEB && memchr(p, '\n', size * n) && __flushw(f))
        return 0;
    return n;
}

size_t fread(void *p, size_t size, size_t n, FILE *f)
{
    char *s = p, *e = s + size * n;
    int k, c;
    while (s < e) {
        if (f->cnt > 0 && !(f->flag & WRITING)) {
            k = e - s < f->cnt ? e - s : f->cnt;
            memcpy(s, f->ptr, k);
            s += k, f->ptr += k, f->cnt -= k;
        } else {
            if ((c = __fill(f)) < 0)
                break;
            *s++ = c;
        }
    }
    return size ? (s - (char *)p) / size : 0;
}

int getc(FILE *f) { return fgetc(f); }
int putc(int c, FILE *f) { return fputc(c, f); }
int getchar(void) { return fgetc(stdin); }
int putchar(int c) { return fputc(c, stdout); }

int ungetc(int c, FILE *f)
{
    if (c < 0 || f->flag & WRITING)
        return EOF;
    __fsetup(f);
    if (!f->base)
        return EOF;
    if (f->ptr == 0)
        f->ptr = f->base;
    if (f->ptr == f->base) {
        if (f->cnt >= f->size)
            return EOF;
        memmove(f->base + 1, f->base, f->cnt);
        f->ptr++;
    }
    *--f->ptr = c;
    f->cnt++;
    f->flag &= ~ISEOF;
    return c;
}

char *fgets(char *s, int n, FILE *f)
{
    char *p = s;
    int c = 0;
    while (--n > 0 && (c = fgetc(f)) >= 0)
        if ((*p++ = c) == '\n')
            break;
    if (p == s)
        return 0;
    *p = 0;
    return s;
}

int fputs(const char *s, FILE *f)
{
    int n = strlen(s);
    return fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int puts(const char *s)
{
    fputs(s, stdout);
    return putchar('\n');
}

FILE *__openfd(FILE *f, int fd, int m)
{
    if (!f) {
        for (f = __files; f; f = f->next)
            if (!(f->flag & OPEN))
                break;
        if (!f) {
            if (!(f = calloc(1, sizeof *f)))
                return 0;
            f->next = __files, __files = f;
        }
    }
    f->ptr = f->base = 0, f->cnt = f->size = 0;
    f->fd = fd;
    f->flag = OPEN | (m == O_RDONLY ? CANR : m == O_WRONLY ? CANW : CANR | CANW);
    return f;
}

int __fmode(const char *m)
{
    int plus = strchr(m, '+') != 0;
    switch (*m) {
    case 'r': return plus ? O_RDWR : O_RDONLY;
    case 'w': return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
    case 'a': return (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
    }
    errno = EINVAL;
    return -1;
}

FILE *fopen(const char *name, const char *m)
{
    int how = __fmode(m), fd;
    if (how < 0 || (fd = open(name, how, 0666)) < 0)
        return 0;
    return __openfd(0, fd, how & 3);
}

FILE *fdopen(int fd, const char *m)
{
    int how = __fmode(m);
    return how < 0 ? 0 : __openfd(0, fd, how & 3);
}

FILE *freopen(const char *name, const char *m, FILE *f)
{
    int how = __fmode(m), fd;
    fclose(f);
    if (how < 0 || (fd = open(name, how, 0666)) < 0)
        return 0;
    return __openfd(f, fd, how & 3);
}

int fclose(FILE *f)
{
    int r;
    if (!(f->flag & OPEN))
        return EOF;
    r = __flushw(f);
    if (close(f->fd) < 0)
        r = EOF;
    if (f->flag & MYBUF)
        free(f->base);
    f->flag = 0, f->base = 0, f->cnt = 0;
    return r;
}

int fseek(FILE *f, long off, int how)
{
    if (f->flag & WRITING)
        __flushw(f);
    else if (how == SEEK_CUR && f->cnt > 0)
        off -= f->cnt;
    f->cnt = 0, f->ptr = f->base;
    f->flag &= ~ISEOF;
    return lseek(f->fd, off, how) < 0 ? -1 : 0;
}

long ftell(FILE *f)
{
    int p = lseek(f->fd, 0, SEEK_CUR);
    if (p < 0)
        return -1;
    if (f->flag & WRITING)
        return p + (f->ptr - f->base);
    return p - f->cnt;
}

void rewind(FILE *f) { fseek(f, 0, 0); clearerr(f); }
int ferror(FILE *f) { return f->flag & ISERR; }
int feof(FILE *f) { return f->flag & ISEOF; }
void clearerr(FILE *f) { f->flag &= ~(ISERR | ISEOF); }
int fileno(FILE *f) { return f->fd; }

int setvbuf(FILE *f, char *buf, int how, size_t n)
{
    __fsetup(f);
    fflush(f);
    if (how == _IONBF)
        f->flag |= NOBUF;
    else if (how == _IOLBF)
        f->flag = f->flag & ~NOBUF | LINEB;
    return 0;
}

void setbuf(FILE *f, char *buf) { if (!buf) setvbuf(f, 0, _IONBF, 0); }

void perror(const char *s)
{
    char *e = strerror(errno);
    if (s && *s) {
        fputs(s, stderr);
        fputs(": ", stderr);
    }
    fputs(e, stderr);
    fputs("\n", stderr);
}
