/* u5 -- i-nodes and free blocks */
#include "unix.h"

int isize(void) { return inode.size0 | inode.size1 << 16; }
void setsize(int n) { inode.size0 = n, inode.size1 = n >> 16; }

/* the block of the current i-node that *u.fofp points into.  If there is
   none it is made, or when `make' is 0, or no space is left, 0 returned. */
int mget(int make)
{
    int n = *u.fofp >> 9, b, i;
    ushort *p;
    char *q;

    if (!(inode.flgs & ILARGE)) {
        if (n < 8) {
            if (!(b = inode.dskp[n]) && make && (b = alloc())) {
                inode.dskp[n] = b;
                setimod();
                clear(b);
            }
            return b;
        }
        if (!make || !(b = alloc()))
            return 0;
        /* make it a large file: the block numbers move into a block */
        p = (ushort *)wslot(b);
        memset(p, 0, 512);
        memcpy(p, inode.dskp, 16);
        dskwr();
        memset(inode.dskp, 0, 16);
        inode.dskp[0] = b;
        inode.flgs |= ILARGE;
        setimod();
    }
    i = n >> 8;
    if (i > 7)
        return 0;
    if (!(b = inode.dskp[i])) {
        if (!make || !(b = alloc()))
            return 0;
        inode.dskp[i] = b;
        setimod();
        clear(b);
    }
    i = b;
    if (!(b = ((ushort *)dskrd(i))[n & 255]) && make && (b = alloc())) {
        q = wslot(i);
        ((ushort *)q)[n & 255] = b;
        dskwr();
        clear(b);
    }
    return b;
}

void clear(int b)
{
    memset(wslot(b), 0, 512);
    dskwr();
}

/* a free block, 0 if there is none */
int alloc(void)
{
    union super *s = cdev ? &mount : &systm;
    int n = s->w[0], i, b;
    static int rot[2];
    int *r = &rot[cdev != 0];

    /* begin where the last one was found */
    if (*r >= n)
        *r = 0;
    for (i = 0; i < n && !s->b[2 + *r]; i++)
        if (++*r == n)
            *r = 0;
    if (i == n)
        return 0;
    for (b = 0; !(s->b[2 + *r] >> b & 1); b++)
        ;
    s->b[2 + *r] &= ~(1 << b);
    if (cdev) mmod = 1; else smod = 1;
    return *r * 8 + b;
}

void free(int b)
{
    union super *s = cdev ? &mount : &systm;
    if (b < 2 || b >= s->w[0] * 8)
        return;
    s->b[2 + (b >> 3)] |= 1 << (b & 7);
    if (cdev) mmod = 1; else smod = 1;
}

/* make i current and see whether the user may: 1 write, 2 read, 020 execute */
void access(int i, int how)
{
    int f;
    iget(i);
    f = inode.flgs;
    if (inode.uid == u.uid)
        f >>= 2;
    if (!(f & how) && u.uid)
        error(EACCES);
}

void setimod(void)
{
    imod = 1;
    inode.mtim[0] = s_time, inode.mtim[1] = s_time >> 16;
}

/* the bit of an i-node and its byte in the map */
int imap(int i, uchar **p)
{
    union super *s = cdev ? &mount : &systm;
    i -= 41;
    *p = s->b + 4 + s->w[0] + (i >> 3);
    return 1 << (i & 7);
}

static void icalc(int i, int write)
{
    int b = i + 31 >> 4, o = (i + 31 & 15) * 32;
    if (write) {
        dskrd(b);
        memcpy(wslot(b) + o, &inode, 32);
        dskwr();
    } else
        memcpy(&inode, dskrd(b) + o, 32);
}

/* make i the current i-node; write the one before if it was changed.
   0 only writes */
int iget(int i)
{
    int d;
    if (i == ii && idev == cdev)
        return i;
    if (imod) {
        imod = 0;
        d = cdev;
        cdev = idev;
        icalc(ii, 1);
        cdev = d;
    }
    if (i) {
        if (!cdev && i == mnti) {
            cdev = mntd;
            i = rootdir;
            if (i == ii && idev == cdev)
                return i;
        }
        ii = i;
        idev = cdev;
        icalc(i, 0);
    }
    return ii;
}

/* free the blocks of file i */
void itrunc(int i)
{
    int k, n;
    ushort b[256];

    iget(i);
    if (ii <= 40)
        return;
    for (k = 0; k < 8; k++) {
        if (!inode.dskp[k])
            continue;
        if (inode.flgs & ILARGE) {
            memcpy(b, dskrd(inode.dskp[k]), 512);
            for (n = 0; n < 256; n++)
                if (b[n])
                    free(b[n]);
        }
        free(inode.dskp[k]);
        inode.dskp[k] = 0;
    }
    inode.flgs &= ~ILARGE;
    setsize(0);
    setimod();
}
