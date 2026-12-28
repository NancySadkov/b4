/* u4 -- interrupts: the clock, the terminals; sleep and wakeup */
#include "unix.h"

int wlist[NCHAN];

static void clock(void)
{
    ++s_time;
    ++*clockp;
    if (uquant > 0)
        --uquant;
}

/* a character came from a terminal */
static void ttyin(struct tty *t, int c)
{
    c &= 0177;
    if (!(t->modes & RAW) && (c == 0177 || c == 034)) {
        t->intr = c;
        while (getc(t->cl) >= 0)        /* forget what was typed before */
            ;
        t->cnt = 0;
        uquant = 0;
        wakeall();
        return;
    }
    if (c == '\r' && t->modes & CRMOD)
        c = '\n';
    if (t->modes & LCASE && c >= 'A' && c <= 'Z')
        c += 'a' - 'A';
    if (cc[t->cl] >= 500)
        return;                         /* nobody reads it */
    putc(t->cl, c);
    if (t->modes & ECHO && c != 4) {
        putc(t->cl + 1, c);
        startty(t);
    }
    if (t->modes & RAW || c == '\n' || c == 4 || cc[t->cl] >= 250)
        wakeup(0, t->cl);
}

/* send characters as long as the device takes them */
void startty(struct tty *t)
{
    static int col[ntty], nl[ntty];
    int c, i = t - tty;

    if (i != ntty - 1) {                /* nothing is on these lines */
        while (getc(t->cl + 1) >= 0)
            ;
        return;
    }
    if (cc[t->cl + 1] <= 100)
        wakeup(1, t->cl + 1);
    if (t->busy)
        return;
    if (nl[i])
        c = nl[i], nl[i] = 0;
    else if (t->modes & XTABS && col[i] & 0400)
        c = ' ';
    else if ((c = getc(t->cl + 1)) < 0)
        return;
    else if (c == '\n' && t->modes & CRMOD && !(t->modes & RAW))
        nl[i] = '\n', c = '\r';
    if (c == '\t' && t->modes & XTABS)
        c = ' ', col[i] |= 0400;
    if (c == '\r')
        col[i] = 0;
    else if (c == '\b')
        col[i] -= (col[i] & 0377) > 0;
    else if (c >= ' ') {
        col[i] = col[i] & 0400 | col[i] + 1 & 0377;
        if (!(col[i] & 7))
            col[i] &= ~0400;
    }
    t->busy = 1;
    kout(P_TTYDATA, c);
}

void intrupt(int dev, int user)
{
    struct tty *t = &tty[ntty - 1];
    switch (dev) {
    case B4D_CLOCK:
        clock();
        break;
    case B4D_TTYI:
        while (kin(P_TTYSTAT) & 1)
            ttyin(t, kin(P_TTYDATA));
        break;
    case B4D_TTYO:
        t->busy = 0;
        startty(t);
        break;
    case B4D_PPTI:
    case B4D_PPTO:
        break;
    default:
        dskint(dev);
    }
}

/* let the one who sleeps on ch run, by way of queue q */
void wakeup(int q, int ch)
{
    int p, s = kspl(7);
    if ((p = wlist[ch])) {
        wlist[ch] = 0;
        putlu(p, q);
        if (q < 2)
            uquant = 0;
    }
    kspl(s);
}

void wakeall(void)
{
    int i;
    for (i = 0; i < NCHAN; i++)
        wakeup(2, i);
}

/* others may sleep on ch already; the one found there is kept on this
   process' stack and runs after it */
void sleep(int ch)
{
    int old, dev, s;
    if (isintr())
        error(EINTR);
    s = kspl(7);
    old = wlist[ch];
    wlist[ch] = u.uno;
    dev = cdev;
    swap();
    cdev = dev;
    if (old) {
        kspl(7);
        putlu(old, 2);
    }
    kspl(s);
    if (isintr())
        error(EINTR);
}

/* is there an interrupt or a quit, and does this process take it */
int isintr(void)
{
    struct tty *t = u.ttyp;
    if (!t || !t->intr || !u.uno)
        return 0;
    if (t->intr == 0177 ? !u.intr : !u.quit)
        return 0;
    return 1;
}
