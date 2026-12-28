/* u0 -- the start */
#include "unix.h"

union super systm, mount;
struct inode inode;
int ii, idev, cdev, imod, smod, mmod, mnti, mntd, rootdir, mpid;
struct proc proc[nproc + 1];
struct tty tty[ntty];
struct file fsp[nfiles];
unsigned *clockp, ecore;
int uquant;
char sstack[8192];
static struct buf bufs[nbuf];
static char buffer[nbuf][512];
struct buf sb0, sb1, swp;
struct buf *bufp[nbuf];

extern void trapv();
extern char icode[], eicode[];

void main(void)
{
    int i;
    struct b4_trap *t;
    int *p;

    ksvec(trapv);
    ksksp((void *)core);
    ecore = kin(P_MEM);
    if (ecore > maxcore)
        ecore = maxcore;
    ecore -= 64;
    ksulim(core, ecore);
    clockp = &systm.s.syst;
    *(int *)0x3fc = kin(P_SWITCH);      /* init looks at them in /dev/mem */

    for (i = 0; i < ntty; i++) {
        tty[i].cl = i == ntty - 1 ? 0 : 4 + 2 * i;
        tty[i].modes = ECHO | CRMOD;
    }
    for (i = 0; i < nbuf; i++) {
        bufp[i] = &bufs[i];
        bufs[i].addr = buffer[i];
        bufs[i].blk = -1;
        bufs[i].cnt = 512;
    }
    sb0.addr = (char *)&systm, sb0.cnt = 1024;
    sb1.addr = (char *)&mount, sb1.cnt = 1024;
    swp.dev = 16;

    memset(&u, 0, sizeof u);
    u.cdir = rootdir = 41;
    u.uno = 1;
    mpid = proc[1].pid = 1;
    proc[1].stat = PRUN;
    uquant = 30;

    sb0.flag = BREAD;
    ppoke();
    while (sb0.flag & (BREAD | BRACT))
        idle(&systm.s.wait);
    if (systm.w[0] == 0 || systm.w[0] > 996)
        panic("no file system on rf0");

    /* process 1 begins with exec("/etc/init", argv) in user mode */
    memcpy((void *)core, icode, eicode - icode);
    u.brk = core + 512;
    p = (int *)(core + 256);
    memcpy(p + 8, "/etc/init", 10);
    p[3] = (int)(p + 8);
    p[4] = (int)(p + 5);
    p[5] = (int)(p + 8);
    p[6] = 0;
    t = (struct b4_trap *)core - 1;
    memset(t, 0, sizeof *t);
    t->ip = core * 2;
    t->sp = (unsigned)p;
    t->psw = 1;
    rtop(t);
}

void kprint(char *s)
{
    for (; *s; s++) {
        if (*s == '\n')
            kout(P_TTYDATA, '\r');
        kout(P_TTYDATA, *s);
    }
}

void panic(char *s)
{
    kspl(7);
    kprint("\npanic: ");
    kprint(s);
    kprint("\n");
    kout(P_POWER, 1);
    for (;;)
        ;
}
