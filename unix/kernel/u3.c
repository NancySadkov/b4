/* u3 -- swapping.  One process is in core, the others are on the swap unit;
   each has room there for all of core */
#include "unix.h"

struct queue runq[3];
static int next;

/* put process p at the end of run queue q */
void putlu(int p, int q)
{
    if (runq[q].first)
        proc[runq[q].last].link = p;
    else
        runq[q].first = p;
    runq[q].last = p;
    proc[p].link = 0;
}

/* wait for something to happen, and charge the time to where */
void idle(unsigned *where)
{
    unsigned *old = clockp;
    int s = kspl(0);
    clockp = where;
    pwait();
    clockp = old;
    kspl(s);
}

static void swpio(int how, int p, unsigned at, char *a, unsigned n)
{
    if (!n)
        return;
    swp.blk = p * 65536 + at / 512;
    swp.addr = a;
    swp.cnt = n;
    swp.flag |= how;
    ppoke();
    while (swp.flag & (BREAD | BWRITE | BRACT | BWACT))
        ;
}

/* the image: the user structure with the kernel stack and core up to the
   break; then the user's stack.  Nothing lives in between. */
void wswap(int p)
{
    proc[p].brk = u.brk + 511 & -512;
    proc[p].sp = u.sp->sp & -512;
    if (proc[p].sp < proc[p].brk || proc[p].sp > ecore)
        proc[p].sp = proc[p].brk;
    swpio(BWRITE, p, 0, (char *)ubase, proc[p].brk - ubase);
    swpio(BWRITE, p, proc[p].sp - ubase, (char *)proc[p].sp, ecore - proc[p].sp);
}

static void rswap(int p)
{
    unsigned brk = proc[p].brk, sp = proc[p].sp;
    swpio(BREAD, p, 0, (char *)ubase, brk - ubase);
    swpio(BREAD, p, sp - ubase, (char *)sp, ecore - sp);
}

/* on the system stack */
static void doswap(void)
{
    if (u.uno)
        wswap(u.uno);
    rswap(next);
    longjmp(u.usp, 1);
}

void tswap(void)
{
    int s = kspl(7);
    putlu(u.uno, 2);
    kspl(s);
    swap();
}

/* give the machine to the first process of the best queue */
void swap(void)
{
    int q, p;

    for (;;) {
        kspl(7);
        for (q = 0; q < 3 && !runq[q].first; q++)
            ;
        if (q < 3)
            break;
        idle(&systm.s.idlet);
    }
    p = runq[q].first;
    runq[q].first = proc[p].link;
    kspl(0);
    if (p != u.uno) {
        next = p;
        if (setjmp(u.usp) == 0)
            callon(doswap, sstack + sizeof sstack);
    }
    uquant = 30;
}
