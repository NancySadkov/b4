/* u6 -- read and write files, special ones too */
#include "unix.h"

/* bytes that go to or from this block */
static int sioreg(void)
{
    int n = 512 - (*u.fofp & 511);
    return n < u.count ? n : u.count;
}

static void moved(int n)
{
    u.nread += n;
    u.count -= n;
    u.base += n;
    *u.fofp += n;
}

static void passc(int c)
{
    *u.base++ = c;
    u.nread++;
    u.count--;
}

static void rtty(struct tty *t)
{
    int c, n;
    if (t->modes & RAW && !t->cnt) {
        while ((c = getc(t->cl)) < 0) {
            kout(P_TTYSTAT, 1);
            sleep(t->cl);
        }
        passc(c);
        while (u.count && (c = getc(t->cl)) >= 0)
            passc(c);
        return;
    }
    if (!t->cnt)
        canon(t);
    n = t->cnt < u.count ? t->cnt : u.count;
    memcpy(u.base, t->ptr, n);
    t->ptr += n, t->cnt -= n;
    u.nread = n;
}

static void wtty(struct tty *t)
{
    int c;
    while (u.count) {
        c = *u.base;
        if (c) {
            while (cc[t->cl + 1] >= 400)
                sleep(t->cl + 1);
            if (putc(t->cl + 1, c) < 0) {
                idle(&systm.s.wait);
                continue;
            }
            if (!t->busy) {
                int s = kspl(5);
                startty(t);
                kspl(s);
            }
        }
        u.base++, u.nread++, u.count--;
    }
}

static void rppt(void)
{
    while (u.count && kin(P_PPTSTAT) == 1)
        passc(kin(P_PPTDATA));
}

static void rmem(void)
{
    unsigned a = *u.fofp, n = kin(P_MEM);
    if (a >= n)
        return;
    if (u.count > n - a)
        u.count = n - a;
    n = u.count;
    memcpy(u.base, (void *)a, n);
    moved(n);
}

static void wmem(void)
{
    unsigned a = *u.fofp, n = kin(P_MEM);
    if (a < 4096 || a >= n || u.count > n - a)
        error(EFAULT);
    n = u.count;
    memcpy((void *)a, u.base, n);
    moved(n);
}

/* read u.count bytes at *u.fofp of file i to u.base */
void readi(int i)
{
    int n, b;

    u.nread = 0;
    if (u.count <= 0)
        return;
    if (i <= 40) {
        if (i == 1) rtty(&tty[ntty - 1]);
        else if (i == 2) rppt();
        else if (i == 3) rmem();
        else if (i <= 13) cdev = i - 4, bread();
        else if (i <= 21) rtty(&tty[i - 14]);
        else error(ENXIO);
        return;
    }
    while (u.count) {
        iget(i);
        n = isize() - *u.fofp;
        if (n <= 0)
            break;
        if (n < u.count)
            u.count = n;
        b = mget(0);
        n = sioreg();
        if (b)
            memcpy(u.base, dskrd(b) + (*u.fofp & 511), n);
        else
            memset(u.base, 0, n);       /* never written */
        moved(n);
    }
}

void writei(int i)
{
    int n, b;
    char *p;

    u.nread = 0;
    if (u.count <= 0)
        return;
    if (i <= 40) {
        if (i == 1) wtty(&tty[ntty - 1]);
        else if (i == 2)
            for (; u.count; u.count--, u.nread++)
                kout(P_PPTDATA, *u.base++);
        else if (i == 3) wmem();
        else if (i <= 13) cdev = i - 4, bwrite();
        else if (i <= 21) wtty(&tty[i - 14]);
        else error(ENXIO);
        return;
    }
    while (u.count) {
        iget(i);
        if (*u.fofp >= 8 * 256 * 512) {
            if (!u.nread)
                error(EFBIG);
            return;
        }
        if (!(b = mget(1))) {
            if (!u.nread)
                error(ENOSPC);
            return;
        }
        n = sioreg();
        if (n != 512)
            dskrd(b);
        p = wslot(b);
        memcpy(p + (*u.fofp & 511), u.base, n);
        dskwr();
        moved(n);
        if (*u.fofp > isize())
            setsize(*u.fofp);
        setimod();
    }
}
