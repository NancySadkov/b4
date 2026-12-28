/* unix.h -- what was the end of u0.s and ux.s: sizes and the system's data

   This is the first edition of unix, routine by routine, for the b4 machine.
   The files u0.c to u9.c hold what u0.s to u9.s did. */

#include "b4isa.h"

typedef unsigned char uchar;
typedef unsigned short ushort;

#define nproc   16
#define nfiles  50
#define ntty    9               /* tty0..tty7 and the console, tty8 */
#define nbuf    64
#define nofile  10
#define ncl     2000

#define ubase   0xfc000                 /* user structure, kernel stack */
#define core    B4_CORE                 /* user memory */
#define maxcore 0x2000000

#define EPERM 1
#define ENOENT 2
#define EINTR 4
#define EIO 5
#define ENXIO 6
#define E2BIG 7
#define ENOEXEC 8
#define EBADF 9
#define ECHILD 10
#define EAGAIN 11
#define ENOMEM 12
#define EACCES 13
#define EFAULT 14
#define EBUSY 16
#define EEXIST 17
#define EXDEV 18
#define ENOTDIR 20
#define EISDIR 21
#define EINVAL 22
#define ENFILE 23
#define EMFILE 24
#define ENOTTY 25
#define EFBIG 27
#define ENOSPC 28

typedef int label[4];

struct tty;

struct file {                   /* fsp */
    int ino;                    /* 0: free */
    int dev;
    int off;
    short cnt;
    uchar mode;                 /* 0 read, 1 write, 2 both */
    uchar del;                  /* delete it at the last close */
};

/* the user structure, swapped with the process */
struct user {
    struct b4_trap *sp;         /* registers of the user */
    label usp;                  /* where swap() resumes */
    label err;                  /* where error() goes */
    int error;
    int cdir;
    int cdev;
    uchar fp[nofile];           /* open files, index+1 in fsp */
    int *fofp;                  /* -> offset of the file at work */
    int dirp;                   /* free place in a directory */
    char *namep;
    int off;
    char *base;
    int count;
    int nread;
    unsigned brk;
    struct tty *ttyp;
    struct { ushort ino; char name[8]; } dirbuf;
    int pri;
    int intr, quit, ilgins;
    int uid, ruid;
    int uno;
};
#define u (*(struct user *)ubase)

struct inode {                  /* as on the disk */
    ushort flgs;
    uchar nlks, uid;
    ushort size0;
    ushort dskp[8];
    ushort ctim[2], mtim[2];
    ushort size1;               /* was spare: high half of the size */
};
#define IALLOC 0100000
#define IDIR    040000
#define ILARGE  010000

/* a super-block: a count and the map of the free blocks, a count and the
   map of the i-nodes; in the root's the clocks follow */
union super {
    ushort w[512];
    uchar b[1024];
    struct {
        uchar maps[1000];
        unsigned time, syst, wait, idlet, chrgt;
        ushort drerr;
    } s;
};
#define s_time  systm.s.time

struct proc { int pid, ppid, link, stat, code; unsigned brk, sp; };
enum { PFREE, PRUN, PWAIT, PZOMB };

struct buf {                    /* an i/o queue entry */
    int flag, dev, blk, cnt;
    char *addr;
};
#define BWRITE  01000
#define BREAD   02000
#define BWACT   010000
#define BRACT   020000
#define BLOCK   040000          /* read ahead, not used yet */
#define BFILL   0100000

struct tty {
    int opens;
    int intr;                   /* interrupt character that came in */
    int modes;
    int cl;                     /* its input list; output is the next one */
    int busy;
    int cnt;                    /* canonicalized line */
    char *ptr;
    char line[300];
};
#define XTABS  02
#define LCASE  04
#define ECHO   010
#define CRMOD  020
#define RAW    040

/* wait channels: the character lists come first */
#define CIO    31
#define NCHAN  40

extern union super systm, mount;
extern struct inode inode;
extern int ii, idev, cdev, imod, smod, mmod, mnti, mntd, mntdd, rootdir, mpid;
extern struct proc proc[nproc + 1];
extern struct tty tty[ntty];
extern struct file fsp[nfiles];
extern struct buf *bufp[nbuf], sb0, sb1, swp;
extern int deverr[17];
extern struct queue { int first, last; } runq[3];
extern int wlist[NCHAN], cc[24];
extern int uquant, sigret;
extern unsigned *clockp, ecore;
extern char sstack[8192];

int kspl(int), kin(int);
void kout(int, int), ksvec(void *), ksksp(void *), ksulim(unsigned, unsigned);
void pwait(void), callon(void (*)(), void *), rtop(void *);
int setjmp(label);
void longjmp(label, int);
void *memcpy(void *, const void *, unsigned);
void *memset(void *, int, unsigned);

/* u0 */ void panic(char *), kprint(char *);
/* u1 */ void error(int), sysexit(int), dump(int);
int okuser(unsigned, unsigned), arg(int);
char *ustr(int);
struct file *getf(int);
/* u2 */ int namei(void), fclose(int);
void sysexec(void), syslink(void), sysunlink(void), sysstat(void), sysfstat(void);
void syschdir(void), syschmod(void), syschown(void), sysbreak(void), sysmkdir(void);
void sysseek(void), systell(void), sysintr(void), sysquit(void), syssetuid(void);
void sysmdate(void), sysilgins(void), maknod(int), anyi(int);
/* u3 */ void tswap(void), swap(void), wswap(int), putlu(int, int), idle(unsigned *);
/* u4 */ void intrupt(int, int), wakeup(int, int), wakeall(void), sleep(int);
int isintr(void);
void startty(struct tty *);
/* u5 */ int mget(int), alloc(void), iget(int), imap(int, uchar **), isize(void);
void free(int), access(int, int), setimod(void), itrunc(int), clear(int), setsize(int);
/* u6 */ void readi(int), writei(int);
/* u7 */ int getc(int), putc(int, int);
void iopen(int, int), iclose(int, int), sysmount(void), sysumount(void);
int canon(struct tty *);
/* u8 */ char *dskrd(int), *wslot(int);
void dskwr(void), ppoke(void), poke(void), bread(void), bwrite(void), dskint(int);
