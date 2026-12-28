/* u2 -- more system calls, and names */
#include "unix.h"

static void isdir(int ino)
{
    if (u.uid) {
        int d = cdev;
        iget(ino);
        if (inode.flgs & IDIR)
            error(EPERM);
        cdev = d;
    }
}

/* write u.dirbuf at u.off into the directory last searched */
static void wdir(int dir)
{
    u.base = (char *)&u.dirbuf;
    u.count = 10;
    u.fofp = &u.off;
    access(dir, 1);
    writei(dir);
    if (u.nread != 10)
        error(ENOSPC);
}

/* namei left u.namep at the last part, u.dirp at a free place */
static void mkdir(int dir)
{
    char *p = u.namep;
    int i;
    memset(u.dirbuf.name, 0, 8);
    for (i = 0; *p; p++) {
        if (*p == '/')
            error(ENOENT);
        if (i < 8)
            u.dirbuf.name[i++] = *p;
    }
    if (!i)
        error(ENOENT);
    u.off = u.dirp;
    wdir(dir);
}

void syslink(void)
{
    int ino, dev, dir;
    char *old = ustr(arg(0)), *new = ustr(arg(1));
    u.namep = old;
    if (!(ino = namei()))
        error(ENOENT);
    dev = cdev;
    iget(ino);
    ino = ii;
    dev = cdev;
    if (inode.nlks == 255)
        error(EFBIG);
    isdir(ino);
    u.namep = new;
    if (namei())
        error(EEXIST);
    dir = ii;
    if (dev != cdev)
        error(EXDEV);
    u.dirbuf.ino = ino;
    mkdir(dir);
    iget(ino);
    inode.nlks++;
    setimod();
}

void sysunlink(void)
{
    int ino, dir, off;
    u.namep = ustr(arg(0));
    if (!(ino = namei()))
        error(ENOENT);
    if (u.dirp < 0)                     /* "/", there is no entry */
        error(EPERM);
    dir = u.pri;
    off = u.off - 10;
    if (ino == rootdir || mnti && !cdev && ino == mnti)
        error(EBUSY);
    isdir(ino);
    u.dirbuf.ino = 0;
    u.off = off;
    wdir(dir);
    iget(ino);
    setimod();
    if (--inode.nlks == 0)
        anyi(ino);
}

/* the last name is gone: free the file now or when it is closed */
void anyi(int ino)
{
    int i;
    uchar *p;
    for (i = 0; i < nfiles; i++)
        if (fsp[i].ino == ino && fsp[i].dev == cdev) {
            fsp[i].del = 1;
            return;
        }
    if (ino <= 40)
        return;
    itrunc(ino);
    inode.flgs = 0;
    i = imap(ino, &p);
    *p &= ~i;
    if (cdev) mmod = 1; else smod = 1;
}

int fclose(int d)
{
    struct file *f = getf(d);
    int ino = f->ino, mode = f->mode;
    u.fp[d] = 0;
    if (--f->cnt <= 0) {
        f->ino = 0;
        if (f->del) {
            int i;
            for (i = 0; i < nfiles; i++)
                if (fsp[i].ino == ino && fsp[i].dev == f->dev) {
                    fsp[i].del = 1;     /* somebody else has it */
                    break;
                }
            if (i == nfiles) {
                iget(ino);
                if (inode.nlks == 0)
                    anyi(ino);
            }
        }
    }
    iclose(ino, mode);
    return 0;
}

/* i-node of the file u.namep, 0 if there is none; then ii is the directory
   it is missing from and u.namep its last part.  When it is found u.pri is
   the directory and u.off is past its entry. */
int mntdd;                              /* the directory with the mount */

int namei(void)
{
    int dir = u.cdir, i, free;
    char *p;

    cdev = u.cdev;
    u.dirp = -1;
    if (*u.namep == '/') {
        u.namep++;
        dir = rootdir;
        cdev = 0;
    }
    u.fofp = &u.off;
    while (*u.namep) {
        if (*u.namep == '/') {
            u.namep++;
            continue;
        }
        access(dir, 2);
        dir = ii;                       /* it may be mounted on */
        if (mnti && cdev == mntd && dir == rootdir && u.namep[0] == '.'
            && u.namep[1] == '.' && (!u.namep[2] || u.namep[2] == '/')) {
            /* leave the mounted file system: .. is that of its place */
            cdev = 0;
            dir = mntdd;
            u.namep++;                  /* and "." does the rest */
            continue;
        }
        if (!(inode.flgs & IDIR))
            error(ENOTDIR);
        free = isize();
        u.off = 0;
        for (;;) {
            u.base = (char *)&u.dirbuf;
            u.count = 10;
            readi(dir);
            if (u.nread < 10) {
                u.dirp = free;
                iget(dir);
                return 0;
            }
            if (!u.dirbuf.ino) {
                if (free == isize())
                    free = u.off - 10;
                continue;
            }
            for (i = 0, p = u.namep; i < 8 && *p && *p != '/'; i++, p++)
                if (u.dirbuf.name[i] != *p)
                    break;
            if (i == 8 || (!*p || *p == '/') && !u.dirbuf.name[i])
                break;
        }
        while (*u.namep && *u.namep != '/')
            u.namep++;
        u.pri = dir;
        u.dirp = free;
        dir = u.dirbuf.ino;
    }
    return dir;
}

#define ARGMAX 32768
static char argbuf[ARGMAX];

void sysexec(void)
{
    struct b4_exec h;
    struct b4_trap *t = u.sp;
    char **av = (char **)arg(1), *s, *d = argbuf;
    int argc = 0, ino, i;
    unsigned sp, end, *w;

    u.namep = ustr(arg(0));
    if (!(ino = namei()))
        error(ENOENT);
    iget(ino);
    ino = ii;
    if (inode.flgs & IDIR || !(inode.flgs & 020))
        error(EACCES);
    if (u.uid) {
        /* it must be readable as well */
        access(ino, 2);
    }
    u.fofp = &u.off, u.off = 0;
    u.base = (char *)&h, u.count = sizeof h;
    readi(ino);
    if (u.nread != sizeof h || h.magic != B4_MAGIC || h.base != core)
        error(ENOEXEC);
    end = core + h.text + h.data + h.bss;
    if (h.text > ecore - core || h.data > ecore - core || h.bss > ecore - core
        || end > ecore - ARGMAX - 65536
        || h.text + h.data + sizeof h > isize())
        error(ENOMEM);
    if (h.entry < core || h.entry >= core + h.text)
        error(ENOEXEC);

    /* the arguments go through the kernel, core is overwritten */
    if (av)
        for (;; av++, argc++) {
            if (!okuser((unsigned)av, 4))
                error(EFAULT);
            if (!*av)
                break;
            s = ustr((int)*av);
            do
                if (d == argbuf + ARGMAX)
                    error(E2BIG);
            while ((*d++ = *s++));
        }

    /* no way back from here */
    if (inode.flgs & 040 && u.uid)
        u.uid = inode.uid;
    if (setjmp(u.err))
        sysexit(0200);
    u.base = (char *)core;
    u.count = h.text + h.data;
    i = u.count;
    readi(ino);
    if (u.nread != i)
        sysexit(0200);
    memset((void *)(core + i), 0, h.bss + 16);
    u.brk = end + 15 & -16;
    u.intr = u.quit = 1;
    u.ilgins = 0;

    i = d - argbuf;
    sp = ecore - i & -4;
    memcpy((void *)sp, argbuf, i);
    s = (char *)sp;
    sp -= 4 * argc + 8;
    w = (unsigned *)sp;
    *w++ = argc;
    for (i = 0; i < argc; i++) {
        *w++ = (unsigned)s;
        while (*s++)
            ;
    }
    *w = 0;
    memset(t->r, 0, sizeof t->r);
    t->ip = h.entry * 2;
    t->sp = sp;
    t->a = t->e = t->nst = t->ft = t->cf = 0;
}

static void stat1(int ino, char *b)
{
    ushort n;
    if (!okuser((unsigned)b, 34))
        error(EFAULT);
    iget(ino);
    n = ii;
    memcpy(b, &n, 2);
    memcpy(b + 2, &inode, 32);
    u.sp->r[0] = 0;
}

void sysstat(void)
{
    char *b = (char *)arg(1);
    int i;
    u.namep = ustr(arg(0));
    if (!(i = namei()))
        error(ENOENT);
    stat1(i, b);
}

void sysfstat(void)
{
    stat1(getf(arg(0))->ino, (char *)arg(1));
}

void syschdir(void)
{
    int i;
    u.namep = ustr(arg(0));
    if (!(i = namei()))
        error(ENOENT);
    access(i, 2);
    if (!(inode.flgs & IDIR))
        error(ENOTDIR);
    u.cdir = ii;
    u.cdev = cdev;
    u.sp->r[0] = 0;
}

static int isown(void)
{
    int i, n = arg(1);
    u.namep = ustr(arg(0));
    if (!(i = namei()))
        error(ENOENT);
    iget(i);
    if (u.uid && inode.uid != u.uid)
        error(EPERM);
    u.sp->r[0] = 0;
    return n;
}

void syschmod(void)
{
    int m = isown();
    if (inode.flgs & IDIR)
        m &= ~060;
    inode.flgs = inode.flgs & ~0377 | m & 0377;
    setimod();
}

void syschown(void)
{
    int n = isown();
    if (u.uid && inode.flgs & 040)
        error(EPERM);
    inode.uid = n;
    setimod();
}

void sysmdate(void)
{
    unsigned t = arg(1);
    isown();
    setimod();
    inode.mtim[0] = t, inode.mtim[1] = t >> 16;
}

void sysbreak(void)
{
    unsigned p = arg(0);
    if (p < core || p > u.sp->sp || u.sp->sp - p < 65536)
        error(ENOMEM);
    if (p > u.brk)
        memset((void *)u.brk, 0, p - u.brk);
    u.brk = p;
    u.sp->r[0] = 0;
}

/* make a file with the mode; u.namep and ii are as namei left them */
void maknod(int mode)
{
    int dir = ii, i, bit, max;
    uchar *p;
    ushort *m = cdev ? mount.w : systm.w;

    if (u.dirp < 0)
        error(EEXIST);
    access(dir, 1);
    dir = ii;
    max = 40 + 8 * m[1 + m[0] / 2];
    for (i = 41; ; i++) {
        if (i > max)
            error(ENOSPC);
        bit = imap(i, &p);
        if (*p & bit)
            continue;
        iget(i);
        if (!(inode.flgs & IALLOC))
            break;
        *p |= bit;                      /* the map was wrong */
    }
    u.dirbuf.ino = i;
    mkdir(dir);
    *p |= bit;
    if (cdev) mmod = 1; else smod = 1;
    iget(i);
    memset(&inode, 0, 32);
    inode.flgs = mode;
    inode.uid = u.uid;
    inode.nlks = 1;
    inode.ctim[0] = s_time, inode.ctim[1] = s_time >> 16;
    setimod();
    u.dirbuf.ino = i;
}

void sysmkdir(void)
{
    int mode = arg(1);
    u.namep = ustr(arg(0));
    if (namei())
        error(EEXIST);
    if (u.uid)
        error(EPERM);
    maknod(IALLOC | IDIR | mode & 017);
    u.sp->r[0] = 0;
}

static int seektell(void)
{
    struct file *f = getf(arg(0));
    int off = arg(1), how = arg(2);
    if (how == 1)
        off += f->off;
    else if (how == 2) {
        iget(f->ino);
        off += isize();
    }
    return off;
}

void sysseek(void)
{
    int n = seektell();
    if (n < 0)
        error(EINVAL);
    u.sp->r[0] = *u.fofp = n;
}

void systell(void) { u.sp->r[0] = seektell(); }

void sysintr(void)
{
    u.intr = arg(0);
    if (u.ttyp)
        u.ttyp->intr = 0;
    u.sp->r[0] = 0;
}

void sysquit(void)
{
    u.quit = arg(0);
    if (u.ttyp)
        u.ttyp->intr = 0;
    u.sp->r[0] = 0;
}

void sysilgins(void) { u.ilgins = arg(0); u.sp->r[0] = 0; }

void syssetuid(void)
{
    int n = arg(0) & 255;
    if (n != u.ruid && u.uid)
        error(EPERM);
    u.uid = u.ruid = n;
    u.sp->r[0] = 0;
}
