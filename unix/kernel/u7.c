/* u7 -- character lists, open and close of special files, mount */
#include "unix.h"

int cc[24];
static short cf[24], cl[24], clnext[ncl];
static char clist[ncl];
static short freel;
static int started;

/* next character of list l, -1 if it is empty */
int getc(int l)
{
    int s = kspl(7), i, c = -1;
    if ((i = cf[l])) {
        c = clist[i] & 0377;
        cf[l] = clnext[i];
        if (!--cc[l])
            cf[l] = cl[l] = 0;
        clnext[i] = freel, freel = i;
    }
    kspl(s);
    return c;
}

int putc(int l, int c)
{
    int s = kspl(7), i;
    if (!started)
        for (started = 1, i = 1; i < ncl; i++)
            clnext[i] = freel, freel = i;
    if (!(i = freel)) {
        kspl(s);
        return -1;
    }
    freel = clnext[i];
    clist[i] = c, clnext[i] = 0;
    if (cl[l])
        clnext[cl[l]] = i;
    else
        cf[l] = i;
    cl[l] = i;
    cc[l]++;
    kspl(s);
    return 0;
}

/* collect a line: # takes back a character, @ all of it, \ makes them
   ordinary; control-d ends it and is not part of it */
int canon(struct tty *t)
{
    int c;
    char *p = t->line;

    t->cnt = 0;
    for (;;) {
        while ((c = getc(t->cl)) < 0) {
            kout(P_TTYSTAT, 1);         /* the device can know it */
            sleep(t->cl);
        }
        if (c == '#' || c == '@') {
            if (p > t->line && p[-1] == '\\') {
                p[-1] = c;
                continue;
            }
            if (c == '@')
                p = t->line;
            else if (p > t->line)
                p--;
            continue;
        }
        if (c == 4)
            break;
        *p++ = c;
        if (c == '\n' || p == t->line + sizeof t->line)
            break;
    }
    t->ptr = t->line;
    t->cnt = p - t->line;
    return t->cnt;
}

static int pptopen;

static void leader(void)
{
    int i;
    for (i = 0; i < 100; i++)
        kout(P_PPTDATA, 0);
}

static struct tty *isatty(int i)
{
    return i == 1 ? &tty[ntty - 1] : i >= 14 && i <= 21 ? &tty[i - 14] : 0;
}

/* mode: 0 read, 1 write, 2 both */
void iopen(int i, int mode)
{
    struct tty *t;

    if (mode != 1)
        access(i, 2);
    if (mode != 0) {
        access(i, 1);
        if (inode.flgs & IDIR)
            error(EISDIR);
    }
    if (i > 40)
        return;
    if ((t = isatty(i))) {
        if (i != 1)
            for (;;)                    /* wait for the carrier */
                sleep(t->cl);
        t->opens++;
        if (!u.ttyp)
            u.ttyp = t;
    } else if (i == 2) {
        if (mode == 0) {
            if (pptopen)
                error(EBUSY);
            pptopen = 1;
        } else
            leader();
    } else if (i > 21)
        error(ENXIO);
}

void iclose(int i, int mode)
{
    struct tty *t;
    if (i > 40)
        return;
    if ((t = isatty(i)))
        t->opens--;
    else if (i == 2) {
        if (mode == 0)
            pptopen = 0;
        else
            leader();
    }
}

/* the unit of a disk or tape by its name */
static int getspl(void)
{
    int i = namei();
    if (!i)
        error(ENOENT);
    if (i < 5 || i > 13)
        error(ENXIO);
    return i - 4;
}

void sysmount(void)
{
    int dev, i;
    if (mnti)
        error(EBUSY);
    if (u.uid)
        error(EPERM);
    u.namep = ustr(arg(0));
    dev = getspl();
    u.namep = ustr(arg(1));
    if (!(i = namei()))
        error(ENOENT);
    if (cdev)
        error(EXDEV);
    mntdd = u.pri;
    iget(i);
    if (!(inode.flgs & IDIR) || i == rootdir)
        error(ENOTDIR);
    while (sb1.flag & (BWRITE | BWACT))
        idle(&systm.s.wait);
    deverr[dev] = 0;
    sb1.dev = dev;
    sb1.blk = 0;
    sb1.flag = BREAD;
    ppoke();
    while (sb1.flag & (BREAD | BRACT))
        idle(&systm.s.wait);
    if (deverr[dev]) {
        deverr[dev] = 0;
        error(EIO);
    }
    if (mount.w[0] == 0 || mount.w[0] & 1 || mount.w[0] > 996
        || mount.w[1 + mount.w[0] / 2] > 1020 - mount.w[0])
        error(EINVAL);
    mntd = dev;
    mnti = i;
    u.sp->r[0] = 0;
}

void sysumount(void)
{
    int dev, i;
    if (u.uid)
        error(EPERM);
    u.namep = ustr(arg(0));
    dev = getspl();
    if (!mnti || dev != mntd)
        error(EINVAL);
    if (u.cdev == dev)
        error(EBUSY);
    for (i = 0; i < nfiles; i++)
        if (fsp[i].ino && fsp[i].dev == dev && fsp[i].ino > 40)
            error(EBUSY);
    cdev = 0;
    iget(rootdir);
    if (mmod) {
        mmod = 0;
        sb1.flag |= BWRITE;
        ppoke();
    }
    while (sb1.flag & (BWRITE | BWACT))
        idle(&systm.s.wait);
    mnti = mntd = 0;
    u.sp->r[0] = 0;
}
