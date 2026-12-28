/* u8 -- disks, drum and tapes; the buffers */
#include "unix.h"

int deverr[17];
static struct buf *active[3];           /* drum, disk, tapes */
static int errst[3];

static int class(int dev) { return dev == 0 || dev == 16 ? 0 : dev == 1 ? 1 : 2; }

/* start what can be started; the oldest requests are at the end */
void poke(void)
{
    int i, c;
    struct buf *b;

    for (i = nbuf + 2; i >= 0; i--) {
        b = i == nbuf + 2 ? &swp : i == nbuf + 1 ? &sb1 : i == nbuf ? &sb0 : bufp[i];
        if (!(b->flag & (BREAD | BWRITE)) || b->flag & (BFILL | BRACT | BWACT))
            continue;
        c = class(b->dev);
        if (active[c])
            continue;
        active[c] = b;
        kout(P_UNIT, b->dev);
        kout(P_BLOCK, b->blk);
        kout(P_ADDR, (int)b->addr);
        kout(P_COUNT, b->cnt);
        kout(P_CMD, b->flag & BREAD ? 1 : 2);
        errst[c] = kin(P_CMD);
        b->flag = b->flag & ~(BREAD | BWRITE) | (b->flag & (BREAD | BWRITE)) << 3 & (BRACT | BWACT);
    }
}

void ppoke(void)
{
    int s = kspl(7);
    poke();
    kspl(s);
}

/* a transfer is done */
void dskint(int dev)
{
    int c = dev == B4D_DRUM ? 0 : dev == B4D_DISK ? 1 : 2;
    struct buf *b = active[c];
    if (!b)
        return;
    active[c] = 0;
    b->flag &= ~(BRACT | BWACT);
    if (errst[c]) {
        deverr[b->dev]++;
        systm.s.drerr++;
        if (b != &sb0 && b != &sb1 && b != &swp)
            b->blk = -1;
    }
    ppoke();
    wakeup(1, CIO);
}

/* the buffer of block blk; 1 if the block is in it already */
static int bufaloc(int blk)
{
    int i, k;
    struct buf *b;

    for (;;) {
        kspl(7);
        for (k = -1, i = 0; i < nbuf; i++) {
            b = bufp[i];
            if (b->dev == cdev && b->blk == blk)
                break;
            if (!(b->flag & (BREAD | BWRITE | BRACT | BWACT | BLOCK | BFILL)))
                k = i;
        }
        if (i < nbuf || k >= 0)
            break;
        idle(&systm.s.wait);
    }
    b = bufp[i < nbuf ? i : k];
    if (i == nbuf) {
        b->dev = cdev;
        b->blk = blk;
        b->flag = 0;
    }
    for (k = i < nbuf ? i : k; k > 0; k--)
        bufp[k] = bufp[k - 1];
    bufp[0] = b;
    return i < nbuf;
}

static struct buf *preread(int blk)
{
    struct buf *b;
    if (!bufaloc(blk)) {
        bufp[0]->flag |= BREAD;
        poke();
    }
    b = bufp[0];
    kspl(0);
    return b;
}

char *dskrd(int blk)
{
    struct buf *b = preread(blk);
    while (b->flag & (BREAD | BRACT))
        idle(&systm.s.wait);
    return b->addr;
}

/* a buffer to be written: the caller fills it and calls dskwr */
char *wslot(int blk)
{
    struct buf *b;
    bufaloc(blk);
    b = bufp[0];
    while (b->flag & (BREAD | BRACT))
        idle(&systm.s.wait);
    b->flag |= BFILL | BWRITE;
    kspl(0);
    return b->addr;
}

void dskwr(void)
{
    bufp[0]->flag &= ~BFILL;
    ppoke();
}

static int dioreg(void)
{
    return u.count < 512 ? u.count : 512;
}

static void tstdeve(void)
{
    if (deverr[cdev]) {
        deverr[cdev] = 0;
        error(EIO);
    }
}

static int nblk(void)
{
    int s = kspl(7), n;
    kout(P_UNIT, cdev);
    n = kin(P_NBLK);
    kspl(s);
    if (!n)
        error(ENXIO);                   /* no tape is mounted */
    return n;
}

/* raw disk and tape: the offset counts blocks */
void bread(void)
{
    int n = nblk(), k;
    char *p;
    while (u.count) {
        if ((unsigned)*u.fofp >= n) {
            if (u.nread)
                return;
            error(ENXIO);
        }
        p = dskrd(*u.fofp);
        tstdeve();
        /* the super-block in use is newer than the one on the disk */
        if (*u.fofp < 2 && (cdev == 0 || mnti && cdev == mntd))
            p = (cdev ? mount.b : systm.b) + 512 * *u.fofp;
        ++*u.fofp;
        k = dioreg();
        memcpy(u.base, p, k);
        u.nread += k, u.count -= k, u.base += k;
    }
}

void bwrite(void)
{
    int n = nblk(), k;
    char *p;
    while (u.count) {
        tstdeve();
        if ((unsigned)*u.fofp >= n) {
            if (u.nread)
                return;
            error(ENXIO);
        }
        k = dioreg();
        if (k < 512)
            dskrd(*u.fofp);
        p = wslot(*u.fofp);
        ++*u.fofp;
        memcpy(p, u.base, k);
        dskwr();
        u.nread += k, u.count -= k, u.base += k;
    }
}
