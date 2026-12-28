/* u1 -- traps and system calls */
#include "unix.h"

static struct { struct b4_trap t; int st[1024]; } sigbuf;
int sigret;

static void sysfork(void), sysread(void), syswrite(void), sysopen(void),
    sysclose(void), syswait(void), syscreat(void), systime(void),
    sysstime(void), sysgetuid(void), sysstty(void), sysgtty(void),
    sysrele(void), sysexit1(void), sysret34(void), sysemt(void);

static void (*const sysent[])(void) = {
    sysrele, sysexit1, sysfork, sysread, syswrite, sysopen, sysclose, syswait,
    syscreat, syslink, sysunlink, sysexec, syschdir, systime, sysmkdir,
    syschmod, syschown, sysbreak, sysstat, sysseek, systell, sysmount,
    sysumount, syssetuid, sysgetuid, sysstime, sysquit, sysintr, sysfstat,
    sysemt, sysmdate, sysstty, sysgtty, sysilgins, sysret34,
};

/* leave the system call with an error */
void error(int e)
{
    u.error = e;
    longjmp(u.err, 1);
}

int okuser(unsigned p, unsigned n)
{
    return p >= core && n <= ecore - core && p <= ecore - n;
}

/* argument of the system call: it is one of the C function around it */
int arg(int i)
{
    unsigned p = u.sp->a + B4_FRAME + 4 * i;
    if (!okuser(p, 4))
        error(EFAULT);
    return *(int *)p;
}

/* an argument that is a string */
char *ustr(int p)
{
    char *s = (char *)p;
    while (okuser((unsigned)s, 1))
        if (!*s++)
            return (char *)p;
    error(EFAULT);
    return 0;
}

/* have the user run a handler; the kernel gets the frame back by call 34 */
static int handler(int f)
{
    struct b4_trap *t = u.sp;
    unsigned n = sizeof *t + t->nst * 4, p = t->sp - n & -8;
    if (!okuser(p, n) || !okuser(f, 1) || p < u.brk)
        return 0;
    memcpy((void *)p, t, n);
    t->sp = p;
    t->ip = f * 2;
    t->nst = t->a = t->e = 0;
    return 1;
}

static void sysret34(void)
{
    struct b4_trap *s = (struct b4_trap *)u.sp->sp;
    if (!okuser((unsigned)s, sizeof *s) || (unsigned)s->nst > 1024
        || !okuser((unsigned)s, sizeof *s + s->nst * 4))
        dump(B4T_FAULT);
    sigret = 1;
}

/* an interrupt or quit for this process: isintr() said so */
static void intract(void)
{
    int c = u.ttyp->intr, f;
    u.ttyp->intr = 0;
    if (c == 0177) {
        f = u.intr;
        if (f < core || !handler(f))
            sysexit(0200);
    } else {
        f = u.quit;
        if (f < core || !handler(f))
            dump(0);
    }
}

struct b4_trap *trap(struct b4_trap *t)
{
    unsigned *oclockp;
    int n;

    if (t->cause == B4T_INT) {
        intrupt(t->arg, t->psw & 1);
        if (!(t->psw & 1))
            return t;
        u.sp = t;
        kspl(0);
        if (uquant <= 0)
            tswap();
    } else {
        oclockp = clockp;
        clockp = &systm.s.syst;
        kspl(0);
        u.sp = t;
        if (t->cause == B4T_SYS) {
            n = t->arg;
            if (setjmp(u.err)) {
                t->r[0] = -1;
                t->r[1] = u.error;
                t->cf = 1;
            } else {
                t->cf = 0;
                if ((unsigned)n >= sizeof sysent / sizeof *sysent)
                    dump(B4T_SYS);
                sysent[n]();
            }
        } else if (t->cause == B4T_ILL && u.ilgins >= core && handler(u.ilgins))
            ;
        else
            dump(t->cause);
        /* write what has changed */
        iget(0);
        if (smod) {
            smod = 0;
            sb0.flag |= BWRITE;
            ppoke();
        }
        if (mmod) {
            mmod = 0;
            sb1.dev = mntd;
            sb1.flag |= BWRITE;
            ppoke();
        }
        if (uquant <= 0)
            tswap();
        clockp = &systm.s.chrgt;
    }
    if (sigret) {
        sigret = 0;
        t = (struct b4_trap *)t->sp;
        kspl(7);
        memcpy(&sigbuf, t, sizeof *t + t->nst * 4);
        t = &sigbuf.t;
        t->psw = 1;
        return t;
    }
    if (isintr())
        intract();
    kspl(7);
    t->psw = 1;
    return t;
}

/* the process did something bad: leave a file "core" and exit */
void dump(int cause)
{
    int i, n;
    char name[5];

    memcpy(name, "core", 5);
    if (!setjmp(u.err)) {
        u.namep = name;
        u.uid = u.ruid;
        if ((i = namei())) {
            iopen(i, 1);
            itrunc(i);
        } else {
            maknod(IALLOC | 014 | 02);
            i = u.dirbuf.ino;
        }
        u.fofp = &u.off, u.off = 0;
        u.sp->cause = cause;
        u.sp->arg = u.brk;
        u.base = (char *)u.sp, u.count = 512;
        writei(i);
        u.off = 512;
        n = ecore - (u.sp->sp & -512);
        if (u.sp->sp < core || u.sp->sp >= ecore)
            n = 0;
        if (n > 65536)
            n = 65536;
        u.base = (char *)(u.sp->sp & -512), u.count = n;
        writei(i);
        u.off = 512 + n;
        n = u.brk - core;
        if (n > 800000)
            n = 800000;
        u.base = (char *)core, u.count = n;
        writei(i);
    }
    sysexit(0200 | cause);
}

static void sysrele(void) { tswap(); }
static void sysexit1(void) { sysexit(arg(0) & 0177); }

void sysexit(int code)
{
    int i, ppid, par = 0;
    struct proc *p = &proc[u.uno], *q;

    u.intr = u.quit = 0;
    for (i = 0; i < nofile; i++)
        if (!setjmp(u.err))
            fclose(i);
    iget(0);
    if (p->pid == 1)
        panic("init is gone");
    for (i = 1; i <= nproc; i++) {
        q = &proc[i];
        if (q->stat && q->ppid == p->pid && q->stat == PZOMB)
            q->stat = PFREE;
        if (q->stat && q->pid == p->ppid)
            par = i;
    }
    p->stat = PFREE;
    p->code = code;
    if (par && proc[par].stat != PZOMB) {
        p->stat = PZOMB;
        if (proc[par].stat == PWAIT) {
            proc[par].stat = PRUN;
            putlu(par, 2);
        }
    }
    u.uno = 0;
    swap();
}

static void syswait(void)
{
    int i, n, me = u.uno;
    struct proc *q;

    for (;;) {
        n = 0;
        for (i = 1; i <= nproc; i++) {
            q = &proc[i];
            if (!q->stat || q->ppid != proc[me].pid)
                continue;
            n++;
            if (q->stat == PZOMB) {
                q->stat = PFREE;
                u.sp->r[0] = q->pid;
                u.sp->r[1] = q->code;
                return;
            }
        }
        if (!n)
            error(ECHILD);
        proc[me].stat = PWAIT;
        swap();
    }
}

static int child;

/* on the system stack: the image that goes to the drum is the child's */
static void forkswap(void)
{
    int me = u.uno;
    u.uno = child;
    u.sp->r[0] = 0;
    wswap(child);
    u.uno = me;
    u.sp->r[0] = proc[child].pid;
    longjmp(u.usp, 2);
}

static void sysfork(void)
{
    int i;
    for (i = 1; proc[i].stat; i++)
        if (i == nproc)
            error(EAGAIN);
    proc[i].stat = PRUN;
    proc[i].pid = ++mpid;
    proc[i].ppid = proc[u.uno].pid;
    child = i;
    if (setjmp(u.usp) == 0)
        callon(forkswap, sstack + sizeof sstack);
    else if (u.sp->r[0]) {
        /* the parent: the files are open once more */
        putlu(child, 2);
        for (i = 0; i < nofile; i++)
            if (u.fp[i])
                fsp[u.fp[i] - 1].cnt++;
    } else if (u.ttyp)
        ;
}

/* the file of descriptor d */
struct file *getf(int d)
{
    struct file *f;
    if ((unsigned)d >= nofile || !u.fp[d])
        error(EBADF);
    f = &fsp[u.fp[d] - 1];
    u.fofp = &f->off;
    cdev = f->dev;
    return f;
}

static struct file *rw1(void)
{
    struct file *f = getf(arg(0));
    u.base = (char *)arg(1);
    u.count = arg(2);
    if (u.count < 0)
        error(EINVAL);
    if (u.count && !okuser((unsigned)u.base, u.count))
        error(EFAULT);
    u.nread = 0;
    return f;
}

static void sysread(void)
{
    struct file *f = rw1();
    if (f->mode == 1)
        error(EBADF);
    readi(f->ino);
    u.sp->r[0] = u.nread;
}

static void syswrite(void)
{
    struct file *f = rw1();
    if (f->mode == 0)
        error(EBADF);
    writei(f->ino);
    u.sp->r[0] = u.nread;
}

/* give the i-node, already opened, a descriptor */
static void op1(int ino, int mode)
{
    int d, i;
    for (d = 0; d < nofile && u.fp[d]; d++)
        ;
    for (i = 0; i < nfiles && fsp[i].ino; i++)
        ;
    if (d == nofile || i == nfiles) {
        iclose(ino, mode);
        error(d == nofile ? EMFILE : ENFILE);
    }
    fsp[i].ino = ino;
    fsp[i].dev = cdev;
    fsp[i].off = 0;
    fsp[i].cnt = 1;
    fsp[i].mode = mode;
    fsp[i].del = 0;
    u.fp[d] = i + 1;
    u.sp->r[0] = d;
}

static void sysopen(void)
{
    int mode = arg(1), i;
    u.namep = ustr(arg(0));
    if ((unsigned)mode > 2)
        error(EINVAL);
    if (!(i = namei()))
        error(ENOENT);
    iopen(i, mode);
    if (i > 40)
        i = ii;                         /* a mounted root, perhaps */
    op1(i, mode);
}

static void syscreat(void)
{
    int mode = arg(1), i;
    u.namep = ustr(arg(0));
    if ((i = namei())) {
        iopen(i, 1);
        itrunc(i);
    } else {
        maknod(IALLOC | mode & 077);
        i = u.dirbuf.ino;
    }
    op1(i, 1);
}

static void sysclose(void)
{
    int d = arg(0);
    getf(d);
    fclose(d);
    u.sp->r[0] = 0;
}

static void systime(void) { u.sp->r[0] = s_time; }

static void sysstime(void)
{
    if (u.uid)
        error(EPERM);
    s_time = arg(0);
    smod = 1;
}

static void sysgetuid(void) { u.sp->r[0] = u.ruid; }
static void sysemt(void) { error(EINVAL); }     /* no such instructions here */

static struct tty *gtty(int **p)
{
    struct file *f = getf(arg(0));
    int i = f->ino;
    *p = (int *)arg(1);
    if (!okuser((unsigned)*p, 12))
        error(EFAULT);
    if (i == 1)
        return &tty[ntty - 1];
    if (i < 14 || i > 21)
        error(ENOTTY);
    return &tty[i - 14];
}

static void sysstty(void)
{
    int *p;
    struct tty *t = gtty(&p);
    while (cc[t->cl + 1])               /* let the output finish */
        sleep(t->cl + 1);
    while (getc(t->cl) >= 0)
        ;
    t->modes = p[2];
    u.sp->r[0] = 0;
}

static void sysgtty(void)
{
    int *p;
    struct tty *t = gtty(&p);
    p[0] = p[1] = 0;
    p[2] = t->modes;
    u.sp->r[0] = 0;
}
