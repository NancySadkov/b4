#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>

extern int __open(const char *, int), __intr(void (*)()), __quit(void (*)());
extern void (*__intrfn)(), (*__quitfn)();
void __intrtr(), __quittr();

int open(const char *name, int how, ...)
{
    int fd, m, mode = (&how)[1];
    if (how & O_CREAT) {
        m = 010 | (mode & 0200 ? 4 : 0) | (mode & 0111 ? 020 : 0)
            | (mode & 04 ? 2 : 0) | (mode & 022 || mode == 0666 || mode == 0777 ? 1 : 0);
        if (how & O_TRUNC || (fd = __open(name, how & 3)) < 0) {
            fd = creat(name, m);
            if (fd >= 0 && (how & 3) == O_RDWR) {
                close(fd);
                fd = __open(name, 2);
            }
        }
    } else if (how & O_TRUNC) {
        fd = __open(name, 0);
        if (fd < 0)
            return fd;
        close(fd);
        fd = creat(name, 017);
    } else
        fd = __open(name, how & 3);
    if (fd >= 0 && how & O_APPEND)
        lseek(fd, 0, 2);
    return fd;
}

int isatty(int fd)
{
    int b[3], e = errno;
    if (gtty(fd, b) >= 0)
        return 1;
    errno = e;
    return 0;
}

/* f: 0 ignore, 1 the usual thing, or a function */
int intr(void (*f)())
{
    __intrfn = f;
    return __intr((int)f & ~1 ? __intrtr : f);
}

int quit(void (*f)())
{
    __quitfn = f;
    return __quit((int)f & ~1 ? __quittr : f);
}

int execl(const char *name, const char *arg, ...)
{
    return execv(name, (char **)&arg);
}

unsigned sleep(unsigned n)
{
    extern unsigned __time(void);
    unsigned t = __time() + n * 60;
    while ((int)(t - __time()) > 0)
        ;
    return 0;
}

char *getcwd(char *buf, size_t n) { return strcpy(buf, "."); }
int remove(const char *name) { return unlink(name); }
int access(const char *name, int how)
{
    int fd = __open(name, 0);
    if (fd < 0)
        return -1;
    close(fd);
    return 0;
}
int mkdir(const char *name, ...) { return makdir(name, 017); }
char *realpath(const char *name, char *buf)
{
    return buf ? strcpy(buf, name) : strdup(name);
}
