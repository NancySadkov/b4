/* b4emu.c -- the b4 machine

   b4emu [options] root.dsk [usr.dsk]    boot UNIX from a disk image
   b4emu -u prog.b4 [args...]            run one program on host files

   Code is translated once from nibbles into threaded register operations
   and kept until somebody writes over it.  License: CC0, like b4.c */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <fcntl.h>
#include <time.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef _WIN32
# define WIN32_LEAN_AND_MEAN
# include <windows.h>
# include <io.h>
# include <conio.h>
#else
# include <unistd.h>
# include <termios.h>
# include <sys/select.h>
# define O_BINARY 0
#endif
#include "b4isa.h"

typedef int32_t i32;
typedef uint32_t u32;
typedef int64_t i64;
typedef uint64_t u64;
typedef uint8_t u8;

#define MAXST 1024
#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)

/* ---------------------------------------------------------------- state */

enum { RT = 4, NT = 8, RZ = 12, RA = 13, RS = 14 };
static i32 r[16];            /* R0-3, translator temporaries, 0, A, S */
static double f[2];
static u32 E, FT;
static int CF, PSW;
static i32 st[MAXST + 16];
static int sp;
static u32 ksp, tvec, ulo, uhi;
static u32 lo, span;         /* accessible memory in the current mode */
static u8 *mem;
static u32 memsize = 32u << 20;
static u32 pending;          /* interrupts */
static int umode;            /* -u: system calls go to the host */

static u64 nblocks;

static void die(const char *fmt, ...);

/* --------------------------------------------------------------- memory */

static inline u32 rd32(u32 a) { u32 v; memcpy(&v, mem + a, 4); return v; }
static inline void wr32(u32 a, u32 v) { memcpy(mem + a, &v, 4); }

typedef struct Op { void *h; u8 d, x, y, z; i32 k; u32 ip, t; } Op;
#define NARENA (1u << 20)
static Op *arena;
static u32 nop = 1;
#define PGSH 13              /* 8192 nibbles to a page */
static u32 **map;
static u8 *cmap;             /* 16 byte granules that hold translated code */

static void inval(u32 page) {
    if (map[page]) memset(map[page], 0, 4 << PGSH);
    if (page && map[page-1]) memset(map[page-1], 0, 4 << PGSH);
    memset(cmap + (page << 8), 0, 256);
}
static void inval_all(void) {
    for (u32 i = 0; i < memsize >> 12; i++)
        if (map[i]) memset(map[i], 0, 4 << PGSH);
    memset(cmap, 0, memsize >> 4);
    nop = 1;
}
/* bulk write: translated code survives when the bytes do not change */
static void bulk(u32 d, const u8 *s, u32 n) {
    u32 a = d, e = d + n;
    while (a < e) {
        u32 pe = (a | 4095) + 1, m;
        if (pe > e) pe = e;
        m = pe - a;
        if (memchr(cmap + (a >> 4), 1, ((pe - 1) >> 4) - (a >> 4) + 1)
            && memcmp(mem + a, s + (a - d), m))
            inval(a >> 12);
        a = pe;
    }
    memmove(mem + d, s, n);
}
static int okrange(u32 a, u32 n) {
    return a >= lo && n <= span && a - lo <= span - n;
}
static void mapmode(void) {
    if (PSW & 1) lo = ulo, span = uhi - ulo;
    else lo = 0, span = memsize;
}

/* ----------------------------------------------------------------- host */

static int batch;            /* input is not a terminal */
static int ineof, idle_ticks;
static FILE *unitf[17];
static u32 unitn[17];
static u8 **swp;
#define SWPCH 4096           /* megabytes */
static FILE *pptin, *pptout;
static u32 p_unit, p_block, p_addr, p_count, p_stat, p_line;
static int switches;
static int inch = -1;
static int feed;             /* batch: a character may be delivered */

#ifdef _WIN32
static double qpf;
static double now(void) {
    LARGE_INTEGER c;
    if (!qpf) { QueryPerformanceFrequency(&c); qpf = 1.0 / c.QuadPart; }
    QueryPerformanceCounter(&c);
    return c.QuadPart * qpf;
}
static DWORD oldin, oldout;
static HANDLE hin, hout;
static void tty_restore(void) {
    if (hin) SetConsoleMode(hin, oldin), SetConsoleMode(hout, oldout);
}
static void tty_init(void) {
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD m;
    batch = !GetConsoleMode(h, &m);
    _setmode(0, O_BINARY); _setmode(1, O_BINARY);
    if (batch) return;
    hin = h; oldin = m; hout = GetStdHandle(STD_OUTPUT_HANDLE);
    GetConsoleMode(hout, &oldout);
    SetConsoleMode(hin, 0);
    SetConsoleMode(hout, oldout | 4);
    atexit(tty_restore);
}
static int tty_ready(void) { return _kbhit(); }
static int tty_get(void) {
    int c = _getch();
    if (c == 0 || c == 0xe0) { _getch(); return -1; }
    return c;
}
static void tty_wait(double s) {
    if (batch) Sleep((DWORD)(s * 1000));
    else {
        if (WaitForSingleObject(hin, (DWORD)(s * 1000 + 1)) == 0 && !_kbhit()) {
            INPUT_RECORD ir; DWORD n;  /* mouse, focus, key up */
            ReadConsoleInput(hin, &ir, 1, &n);
        }
    }
}
#else
static double now(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static struct termios oldt;
static void tty_restore(void) { tcsetattr(0, TCSANOW, &oldt); }
static void tty_init(void) {
    struct termios t;
    batch = !isatty(0);
    if (batch) return;
    tcgetattr(0, &oldt); t = oldt;
    t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    t.c_iflag &= ~(IXON | ICRNL);
    tcsetattr(0, TCSANOW, &t);
    atexit(tty_restore);
}
static int sel(double s) {
    fd_set fs; struct timeval tv = { 0, (long)(s * 1e6) };
    FD_ZERO(&fs); FD_SET(0, &fs);
    return select(1, &fs, 0, 0, &tv) > 0;
}
static int tty_ready(void) { return sel(0); }
static int tty_get(void) { u8 c; return read(0, &c, 1) == 1 ? c : 5; /* hung up */ }
static void tty_wait(double s) { if (batch) usleep((int)(s * 1e6)); else sel(s); }
#endif

static void die(const char *fmt, ...) {
    va_list ap;
    fflush(stdout);
    va_start(ap, fmt);
    fprintf(stderr, "\r\nb4emu: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\r\n");
    va_end(ap);
    exit(2);
}

static void poweroff(int code) {
    fflush(stdout);
    for (int i = 0; i < 17; i++) if (unitf[i]) fclose(unitf[i]);
    if (pptout) fclose(pptout);
    if (!batch) printf("\r\n");
    exit(code);
}

static double nexttick, peekt;
static int peekc = -2;
static void hostpoll(void) {
    double t = now();
    if (t >= nexttick) {
        pending |= 1 << B4D_CLOCK;
        nexttick += 1.0 / 60;
        if (t - nexttick > 2) nexttick = t;  /* the host was asleep */
    }
    if (inch < 0) {
        int c = -1;
        if (batch) {
            /* a line when somebody waits for one; an interrupt or quit
               character comes a while after what was before it */
            if (!ineof && peekc == -2) {
                peekc = getchar();
                if (peekc == '\r') peekc = getchar();
                if (peekc == EOF) ineof = 1, peekc = -1;
                peekt = t;
            }
            if (!ineof && peekc != -2 && ((peekc == 0177 || peekc == 034) ? t > peekt + 1 : feed)) {
                c = peekc, peekc = -2;
                if (c == '\n' || c == 4) feed = 0;
            }
        } else if (tty_ready()) {
            c = tty_get();
            if (c == 5) poweroff(0);              /* ctrl-e, as in simh */
            if (c == 8 || c == 0177) c = '#';     /* backspace erases */
            if (c == 3) c = 0177;                 /* ctrl-c interrupts */
        }
        if (c >= 0) inch = c, pending |= 1 << B4D_TTYI;
    }
}

/* wai: nothing to do until an interrupt */
static void idle(void) {
    fflush(stdout);
    if (pending) return;
    hostpoll();
    if (pending) { idle_ticks = 0; return; }
    if (batch && ineof && ++idle_ticks > (feed ? 30 : 1200)) poweroff(0);
    double d = nexttick - now();
    if (d > 0) tty_wait(d);
    hostpoll();
}

static u8 *swpat(u32 a) {
    u32 c = a >> 20;
    if (c >= SWPCH) die("swap address %u", a);
    if (!swp) swp = calloc(SWPCH, sizeof *swp);
    if (!swp[c] && !(swp[c] = calloc(1, 1 << 20))) die("out of memory");
    return swp[c] + (a & 0xfffff);
}
static void diskio(int cmd) {
    static u8 buf[65536];
    u32 a = p_addr, n = p_count, u = p_unit;
    p_stat = 1;
    if (a >= memsize || n > memsize - a) die("dma outside memory %x+%x", a, n);
    if (u == 16) {
        u64 at = (u64)p_block * 512;
        while (n) {
            u32 m = 0x100000 - (at & 0xfffff);
            if (m > n) m = n;
            u8 *p = swpat((u32)at);
            if (cmd == 1) bulk(a, p, m); else memcpy(p, mem + a, m);
            a += m; at += m; n -= m;
        }
        p_stat = 0;
        pending |= 1 << B4D_DRUM;
        return;
    }
    if (u < 16 && unitf[u] && p_block < unitn[u]
        && (u64)p_block * 512 + n <= (u64)unitn[u] * 512 && n <= sizeof buf) {
        fseek(unitf[u], p_block * 512L, SEEK_SET);
        if (cmd == 1) {
            if (fread(buf, 1, n, unitf[u]) == n) bulk(a, buf, n), p_stat = 0;
        } else if (fwrite(mem + a, 1, n, unitf[u]) == n && !fflush(unitf[u]))
            p_stat = 0;
    }
    pending |= 1 << (u == 0 ? B4D_DRUM : u == 1 ? B4D_DISK : B4D_TAPE);
}
static int pptc = -2;
static u32 portin(u32 p) {
    int c;
    switch (p) {
    case P_TTYSTAT: return inch >= 0;
    case P_TTYDATA: c = inch; inch = -1; return c < 0 ? 0 : c;
    case P_PPTSTAT:
        if (!pptin) return 2;
        if (pptc == -2) pptc = getc(pptin);
        return pptc < 0 ? 2 : 1;
    case P_PPTDATA: c = pptc; pptc = -2; pending |= 1 << B4D_PPTI; return c < 0 ? 0 : c;
    case P_CMD: return p_stat;
    case P_NBLK: return p_unit == 16 ? SWPCH * 2048u : p_unit < 16 ? unitn[p_unit] : 0;
    case P_MEM: return memsize;
    case P_SWITCH: return switches;
    }
    return 0;
}
static void portout(u32 p, u32 v) {
    switch (p) {
    case P_TTYDATA: putchar(v & 0177); pending |= 1 << B4D_TTYO; break;
    case P_PPTSTAT: if (pptin && v == 0) rewind(pptin), pptc = -2; else pending |= 1 << B4D_PPTI; break;
    case P_PPTDATA: if (pptout) putc(v & 255, pptout); pending |= 1 << B4D_PPTO; break;
    case P_TTYSTAT: feed = 1; break;    /* a program wants to read */
    case P_UNIT: p_unit = v; break;
    case P_BLOCK: p_block = v; break;
    case P_ADDR: p_addr = v; break;
    case P_COUNT: p_count = v; break;
    case P_CMD: diskio(v); break;
    case P_POWER: poweroff(v); break;
    case P_LINE: p_line = v; break;
    }
}

/* ------------------------------------------------------ host system calls */

#ifndef O_ACCMODE
#define O_ACCMODE 3
#endif
static int ucode;
static u32 brk0;
static double t0;
static int hostsys(int n) {    /* 0: ok, 1: program finished */
    u32 a[4] = {0};
    i32 v = -1;
    int fl;
    for (int i = 0; i < 4; i++)
        if (okrange(r[RA] + 12 + 4*i, 4)) a[i] = rd32(r[RA] + 12 + 4*i);
#define PATH(p) (okrange(p, 1) && memchr(mem + (p), 0, uhi - (p)) ? (char*)mem + (p) : "")
    CF = 0;
    switch (n) {
    case 1: ucode = a[0]; return 1;
    case 3: if (okrange(a[1], a[2])) {
            u8 *b = malloc(a[2] + 1);
            v = read(a[0], b, a[2]);
            if (v > 0) bulk(a[1], b, v);
            free(b); } break;
    case 4: if (okrange(a[1], a[2])) v = write(a[0], mem + a[1], a[2]); break;
    case 5: v = open(PATH(a[0]), (a[1] ? O_WRONLY : O_RDONLY) | O_BINARY); break;
    case 6: v = a[0] > 2 ? close(a[0]) : 0; break;
    case 8: v = open(PATH(a[0]), O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0666); break;
    case 10: v = remove(PATH(a[0])); break;
    case 13: v = (i32)((now() - t0) * 60); break;
    case 17: v = brk0; if (a[0] >= B4_CORE && a[0] < (u32)r[RS] - 65536) brk0 = a[0], v = 0; break;
    case 19: v = lseek(a[0], (i32)a[1], a[2]); break;
    case 20: v = lseek(a[0], 0, 1); break;
    case 24: v = 0; break;
    case 31: case 32: v = -1; break;
    default: fl = n; fprintf(stderr, "b4emu: system call %d is not there in -u mode\n", fl);
    }
    if (v < 0) CF = 1;
    r[0] = v;
    return 0;
}

/* ----------------------------------------------------------- translator */

#define BINOPS(X) \
  X(ADD, (u32)a + (u32)b) X(SUB, (u32)a - (u32)b) X(MUL, (u32)a * (u32)b) \
  X(AND, a & b) X(OR, a | b) X(XOR, a ^ b) \
  X(SHL, (u32)a << (b & 31)) X(SHR, (u32)a >> (b & 31)) X(SAR, a >> (b & 31)) \
  X(DIV, b == -1 ? 0 - (u32)a : a / b) X(MOD, b == -1 ? 0 : a % b) \
  X(UDIV, (u32)a / (u32)b) X(UMOD, (u32)a % (u32)b)
#define CMPOPS(X) \
  X(EQ, a == b) X(NE, a != b) X(LT, a < b) X(LE, a <= b) X(GT, a > b) X(GE, a >= b) \
  X(ULT, (u32)a < (u32)b) X(ULE, (u32)a <= (u32)b) X(UGT, (u32)a > (u32)b) X(UGE, (u32)a >= (u32)b)

enum {
#define X(n, e) B_##n,
    BINOPS(X) CMPOPS(X)
#undef X
    NBIN
};
enum {
    H_RR = 0, H_RI = H_RR + NBIN,        /* t = x op y, t = x op k */
    H_JRR = H_RI + NBIN, H_JRI = H_JRR + NBIN,  /* compare and jump */
    H_REST = H_JRI + NBIN,
    H_LEA = H_REST, H_LDW, H_LDB, H_LDUB, H_LDH, H_LDUH, H_STW, H_STB, H_STH,
    H_PSH, H_ENT, H_PUSH, H_POPR, H_DROP, H_PICK, H_RWS, H_SWAP,
    H_JMP, H_JMPR, H_JREL, H_CALL, H_CALLR, H_CALLF, H_RUN, H_RET, H_LOOP,
    H_BLE, H_DFN, H_SLOW, H_SYS, H_ILL, H_FAULTX, H_DIVCHK, H_DIVCHKI, H_NUM
};
static void *hd[H_NUM];

static u32 fetchlim;
#define NIB(ip) ((ip) & 1 ? mem[(ip) >> 1] >> 4 : mem[(ip) >> 1] & 15)

/* find the matching bracket; returns ip after it or 0 */
static u32 match(u32 ip, int dir, int open, int close) {
    int depth = 0;
    u32 lim = (dir > 0 ? fetchlim : lo) * 2;
    for (;; ip += dir) {
        if (ip == lim) return 0;
        int c = NIB(ip);
        if (c == open) depth++;
        else if (c == close && !depth--) return ip + 1;
    }
}
static int rdnum(u32 *ipp, i32 *vp) {
    u32 ip = *ipp, v = 0, b = 1;
    for (;;) {
        if (ip >> 1 >= fetchlim) return 0;
        int c = NIB(ip); ip++;
        if (c < 10) v = v * 10 + c, b *= 10;
        else if (c < 12) { *vp = v + (c == BCD_P ? b : 0); *ipp = ip; return 1; }
        else return 0;
    }
}

typedef struct { u8 r; i32 k; } It;    /* value r[r]+k */
static It sy[16];
static int ns;
static u32 lastop;                     /* the op that made the value on top */

static Op *emit(int h, int d, int x, int y, i32 k, u32 ip, u32 t) {
    Op *o = arena + nop++;
    o->h = hd[h]; o->d = d; o->x = x; o->y = y; o->z = 0; o->k = k; o->ip = ip; o->t = t;
    return o;
}
static void flush(u32 ip) {
    for (int i = 0; i < ns; i++) emit(H_PUSH, 0, sy[i].r, 0, sy[i].k, ip, 0);
    ns = 0;
}
static int tmp(int x1, int x2, u32 ip) {
    static int rr;
    for (int n = 0; n < NT; n++) {
        int t = RT + (rr++ & (NT-1)), i;
        for (i = 0; i < ns && sy[i].r != t; i++);
        if (i == ns && t != x1 && t != x2) return t;
    }
    flush(ip);
    return tmp(x1, x2, ip);
}
static void keep(int reg, u32 ip) {   /* reg is about to change */
    for (int i = 0; i < ns; i++) if (sy[i].r == reg) {
        int t = tmp(-1, -1, ip);
        if (!ns) return;
        emit(H_LEA, t, reg, 0, sy[i].k, ip, 0);
        sy[i].r = t; sy[i].k = 0;
    }
}
static void psh(int reg, i32 k, u32 ip) {
    if (ns == 7) flush(ip);
    sy[ns].r = reg; sy[ns++].k = k;
}
static It pp(int other, u32 ip) {
    It v;
    if (ns) return sy[--ns];
    v.r = tmp(other, -1, ip); v.k = 0;
    emit(H_POPR, v.r, 0, 0, 0, ip, 0);
    return v;
}
static int inreg(It v, int other, u32 ip) {
    if (!v.k) return v.r;
    int t = tmp(other, v.r, ip);
    emit(H_LEA, t, v.r, 0, v.k, ip, 0);
    return t;
}
static void setreg(int d, u32 ip) {
    u32 n0 = nop;
    It v = pp(-1, ip);
    int used = 0;
    for (int i = 0; i < ns; i++) used |= sy[i].r == v.r;
    keep(d, ip);
    if (nop == n0 && lastop == nop-1 && arena[lastop].d == v.r && v.r >= RT
        && v.r < RT+NT && !v.k && !used) arena[lastop].d = d;
    else emit(H_LEA, d, v.r, 0, v.k, ip, 0);
    lastop = 0;
}
static i32 fold(int op, i32 a, i32 b) {
    switch (op) {
#define X(n, e) case B_##n: return e;
    X(ADD, (u32)a + (u32)b) X(SUB, (u32)a - (u32)b) X(MUL, (u32)a * (u32)b)
#undef X
    }
    return 0;
}
static void bin(int op, It a, It b, u32 ip) {
    int t, x, y;
    if (op <= B_MUL && a.r == RZ && b.r == RZ) { psh(RZ, fold(op, a.k, b.k), ip); return; }
    if (op == B_ADD && b.r == RZ) { psh(a.r, a.k + b.k, ip); return; }
    if (op == B_ADD && a.r == RZ) { psh(b.r, a.k + b.k, ip); return; }
    if (op == B_SUB && b.r == RZ) { psh(a.r, a.k - b.k, ip); return; }
    if (op == B_MUL && a.r == RZ) { It c = a; a = b; b = c; }
    x = inreg(a, b.r, ip);
    if (b.r == RZ) {
        if (op >= B_DIV && op <= B_UMOD) emit(H_DIVCHKI, 0, 0, 0, b.k, ip, 0);
        t = tmp(x, -1, ip);
        emit(H_RI + op, t, x, 0, b.k, ip, 0);
    } else {
        y = inreg(b, x, ip);
        if (op >= B_DIV && op <= B_UMOD) emit(H_DIVCHK, 0, 0, y, 0, ip, 0);
        t = tmp(x, y, ip);
        emit(H_RR + op, t, x, y, 0, ip, 0);
    }
    lastop = nop - 1;
    arena[lastop].z = op + 1;
    psh(t, 0, ip);
}
static void ldop(int h, u32 ip) {
    It a = pp(-1, ip);
    int t = tmp(-1, -1, ip);
    emit(h, t, a.r, 0, a.k, ip, 0);
    lastop = nop - 1;
    psh(t, 0, ip);
}
static void stop(int h, u32 ip) {
    It a = pp(-1, ip), v;
    if (!ns) { v = pp(a.r, ip); }
    else v = pp(a.r, ip);
    int x = inreg(v, a.r, ip);
    emit(h, 0, a.r, x, a.k, ip, 0);
}

/* Functions defined with `:'.  What the text of B4_DEFS defines is known
   here: a comparison then takes one step instead of a call, and the short
   ones without brackets are put in place of the call.  This is done only
   when the definition in memory is that text; -c turns it off. */
static int plain;                      /* call them all */
static int leaned[2];                  /* translated code relies on definitions */
static struct { u32 s, e; } shadow[2][B4_NFUNC];

static int deflook(u32 v, u32 *s, u32 *e) {
    if (!FT || !okrange(FT + v * 8, 8)) return 0;
    *s = rd32(FT + v * 8), *e = rd32(FT + v * 8 + 4);
    return *e != 0;
}
static const struct { const char *name, *body; short op; } known[B4_NFUNC] = {
#define X(id, name, body) [id] = { #name, body, -1 },
    B4_DEFS(X)
#undef X
};
static const struct { u8 id, op, zero; } fused[] = {
    { F_eq, B_EQ }, { F_ne, B_NE }, { F_lt, B_LT }, { F_le, B_LE }, { F_gt, B_GT }, { F_ge, B_GE },
    { F_ult, B_ULT }, { F_ule, B_ULE }, { F_ugt, B_UGT }, { F_uge, B_UGE },
    { F_not, B_EQ, 1 }, { F_bool, B_NE, 1 }
};
/* is function v defined as the text says, and all it calls too? */
static int asknown(u32 v) {
    static const char ops[] = "0+-*$=?!,:.@[]<>";
    static const char *fnn[B4_NFUNC];
    u32 s, e;
    const char *p, *q;
    if (!fnn[F_g0]) {
#define X(id, name) fnn[id] = #name;
        B4_FUNCS(X)
#undef X
    }
    if (v >= B4_NFUNC || !known[v].body || !deflook(v, &s, &e) || (e >> 1) >= fetchlim) return 0;
    for (p = known[v].body; *p; ) {
        i32 n;
        if (*p >= '0' && *p <= '9' || *p == '.') {
            if (s >= e || NIB(s) != C_BCD || (s++, !rdnum(&s, &n))) return 0;
            if (*p != '.') {
                if ((u32)n != strtoul(p, (char **)&p, 10)) return 0;
            } else {
                u32 a = n;
                const char *nm = a >= B4_NFUNC ? 0 : known[a].body ? known[a].name : fnn[a];
                for (q = ++p; *q >= 'a' && *q <= 'z' || q > p && *q >= '0' && *q <= '9'; q++) ;
                if (!nm || strlen(nm) != q - p || memcmp(nm, p, q - p)) return 0;
                if (known[a].body && !asknown(a)) return 0;
                if (NIB(s) != C_RUN) return 0;
                s++, p = q;
            }
        } else {
            if (s >= e || NIB(s) != strchr(ops, *p) - ops) return 0;
            s++, p++;
        }
    }
    return s == e;
}

/* bytes needed on the data stack are checked in the slow path only */
static u32 decode(u32 ip0) {
    u32 rip = 0, rend = 0;             /* in the text of a function: its caller and end */
    u32 ip = ip0, first, here;
    u32 pgend = ((ip0 >> PGSH) + 1) << PGSH;
    int c, n = 0;
    i32 v;
    It a, b;

    if (nop > NARENA - 4096) inval_all();
    fetchlim = lo + span;
    first = nop;
    ns = 0; lastop = 0;
#define EMIT(h, d, x, y, k, t) emit(h, d, x, y, k, here, t)
    for (;;) {
        if (rend && ip == rend) ip = rip, rend = 0;
        if (!rend) here = ip;
        if (ip >> 1 >= fetchlim) { flush(here); EMIT(H_FAULTX, 0,0,0, ip >> 1, 0); break; }
        if (!rend && (ip >= pgend || ++n > 900)) { flush(here); EMIT(H_JMP, 0,0,0, 0, ip); break; }
        c = NIB(ip); ip++;
        switch (c) {
        case C_BCD:
            if (!rdnum(&ip, &v)) { flush(here); EMIT(H_ILL, 0,0,0,0,0); goto end; }
            psh(RZ, v, here);
            continue;
        case C_ADD: a = pp(-1, here); b = pp(a.r, here); bin(B_ADD, a, b, here); continue;
        case C_SUB: a = pp(-1, here); b = pp(a.r, here); bin(B_SUB, a, b, here); continue;
        case C_MUL: a = pp(-1, here); b = pp(a.r, here); bin(B_MUL, a, b, here); continue;
        case C_RWS:
            a = pp(-1, here);
            if (a.r == RZ && a.k >= 0 && a.k < ns) { b = sy[ns-1-a.k]; psh(b.r, b.k, here); }
            else { psh(a.r, a.k, here); flush(here); EMIT(H_RWS, 0,0,0,0,0); }
            continue;
        case C_RDA: setreg(RA, here); continue;
        case C_STA: psh(RA, 0, here); continue;
        case C_POP: if (ns) ns--; else EMIT(H_DROP, 0,0,0,0,0); continue;
        case C_SWP:
            if (ns < 2) { flush(here); EMIT(H_SWAP, 0,0,0,0,0); }
            else { a = sy[ns-1]; sy[ns-1] = sy[ns-2]; sy[ns-2] = a; }
            continue;
        case C_DFN: flush(here); EMIT(H_DFN, 0,0,0,0, ip); goto end;
        case C_RET: flush(here); EMIT(H_RET, 0,0,0,0,0); goto end;
        case C_JAO: {
            u32 t, q = ip, old = nop;
            i32 disp, id;
            int cond = -1;
            Op cmp;
            a = pp(-1, here);
            if (nop == old && lastop == nop-1 && arena[lastop].z > B_EQ && !a.k
                && arena[lastop].d == a.r) {
                int dup = 0;
                for (int i = 0; i < ns; i++) dup |= sy[i].r == a.r;
                if (!dup) { cmp = arena[--nop]; lastop = 0; cond = cmp.z - 1; }
            }
            if (cond < 0) {             /* r + k is not 0: r is not -k */
                memset(&cmp, 0, sizeof cmp);
                cmp.x = a.r; cmp.k = -(u32)a.k; cmp.h = hd[H_RI]; cond = B_NE;

            }
            flush(here);
            /* "c[n.jf]": a plain conditional jump */
            if (NIB(q) == C_BCD && (q++, rdnum(&q, &disp)) && NIB(q) == C_BCD
                && (q++, rdnum(&q, &id)) && (id == F_jf || id == F_jb)
                && NIB(q) == C_RUN && NIB(q+1) == C_JAC) {
                t = (((q + 1) + 1) >> 1) + (id == F_jf ? disp : -disp);
                t *= 2; ip = q + 2;
            } else {
                static const u8 inv[] = { B_NE, B_EQ, B_GE, B_GT, B_LE, B_LT, B_UGE, B_UGT, B_ULE, B_ULT };
                t = match(ip, 1, C_JAO, C_JAC);
                if (!t) { EMIT(H_ILL, 0,0,0,0,0); goto end; }
                cond = inv[cond - B_EQ];
            }
            if (cmp.z && cmp.h == hd[H_RR + cmp.z - 1])
                EMIT(H_JRR + cond, 0, cmp.x, cmp.y, 0, t);
            else EMIT(H_JRI + cond, 0, cmp.x, 0, cmp.k, t);
            continue;
        }
        case C_JBO: {
            u32 t = match(ip, 1, C_JBO, C_JBC);
            a = pp(-1, here); v = inreg(a, -1, here);
            flush(here);
            if (!t) { EMIT(H_ILL, 0,0,0,0,0); goto end; }
            EMIT(H_BLE, 0, v, 0, 0, t);
            continue;
        }
        case C_JAC: case C_JBC: {
            u32 t;
            flush(here);
            t = here ? match(here - 1, -1, c, c == C_JAC ? C_JAO : C_JBO) : 0;
            /* an unmatched one only matters when it is taken */
            EMIT(H_LOOP, 0,0,0, t != 0, t);
            continue;
        }
        case C_RUN: {
            u32 t, base = (ip + 1) >> 1;
            a = pp(-1, here);
            if (a.r != RZ) {
                v = inreg(a, -1, here);
                flush(here); EMIT(H_RUN, 0, v, 0, 0, ip); goto end;
            }
            v = a.k;
            if ((u32)v >= B4_NUSER) {
                flush(here); EMIT(H_CALL, 0,0,0, ip, (u32)v * 2); goto end;
            }
            {
                u32 s, e;
                int def = deflook(v, &s, &e);
                leaned[PSW & 1] = 1;
                if (def && !plain && !rend && asknown(v)) {
                    int i, m = sizeof fused / sizeof *fused;
                    for (i = 0; i < m && fused[i].id != v; i++) ;
                    if (i < m) {
                        if (fused[i].zero) b.r = RZ, b.k = 0, a = pp(-1, here);
                        else b = pp(-1, here), a = pp(b.r, here);
                        bin(fused[i].op, a, b, here);
                    } else
                        rip = ip, rend = e, ip = s;
                    continue;
                }
                if (def || v >= B4_NFUNC) { flush(here); EMIT(H_CALLF, 0,0,0, v, ip); goto end; }
            }
            switch (v) {
            case F_g0: case F_g1: psh(v - F_g0, 0, here); continue;
            case F_g2: case F_g3: psh(v - F_g2 + 2, 0, here); continue;
            case F_s0: setreg(0, here); continue;
            case F_s1: setreg(1, here); continue;
            case F_s2: case F_s3: setreg(v - F_s2 + 2, here); continue;
            case F_jf: case F_jb:
                a = pp(-1, here);
                if (a.r == RZ) { t = base + (v == F_jf ? a.k : -a.k); flush(here); EMIT(H_JMP, 0,0,0,0, t*2); }
                else { c = inreg(a, -1, here); flush(here); EMIT(H_JREL, 0, c, v == F_jb, base, 0); }
                goto end;
            case F_jmp:
                a = pp(-1, here); c = inreg(a, -1, here); flush(here);
                EMIT(H_JMPR, 0, c, 0, 0, 0); goto end;
            case F_ldw: ldop(H_LDW, here); continue;
            case F_ldb: ldop(H_LDB, here); continue;
            case F_ldub: ldop(H_LDUB, here); continue;
            case F_ldh: ldop(H_LDH, here); continue;
            case F_lduh: ldop(H_LDUH, here); continue;
            case F_stw: stop(H_STW, here); continue;
            case F_stb: stop(H_STB, here); continue;
            case F_sth: stop(H_STH, here); continue;
            case F_psh: a = pp(-1, here); keep(RS, here); EMIT(H_PSH, 0, a.r, 0, a.k, 0); continue;
            case F_adj:
                a = pp(-1, here); keep(RS, here);
                if (a.r == RZ) EMIT(H_LEA, RS, RS, 0, a.k, 0);
                else EMIT(H_RR + B_ADD, RS, RS, inreg(a, -1, here), 0, 0);
                continue;
            case F_ent:
                a = pp(-1, here); keep(RA, here); keep(RS, here);
                if (a.r == RZ) EMIT(H_ENT, 0,0,0, a.k, 0);
                else { c = inreg(a, -1, here); EMIT(H_LEA, RA, RS, 0, 0, 0);
                       EMIT(H_RR + B_SUB, RS, RS, c, 0, 0); }
                continue;
            case F_gsp: psh(RS, 0, here); continue;
            case F_ssp: setreg(RS, here); continue;
#define X(id, B) case id: b = pp(-1, here); a = pp(b.r, here); bin(B, a, b, here); continue;
            X(F_and, B_AND) X(F_or, B_OR) X(F_xor, B_XOR) X(F_shl, B_SHL) X(F_shr, B_SHR) X(F_sar, B_SAR)
            X(F_div, B_DIV) X(F_mod, B_MOD) X(F_udiv, B_UDIV) X(F_umod, B_UMOD)
#undef X
            case F_gip: psh(RZ, base, here); continue;
            case F_sys: flush(here); EMIT(H_SYS, 0,0,0,0, ip); goto end;
            default:
                flush(here); EMIT(H_SLOW, 0,0,0, v, ip);
                if (v >= 90 && v < 98 || v <= 3 || v == 80 || v == 81 || v == 83) goto end;
                continue;
            }
        }
        }
    }
end:
    if (ip >> 1 < memsize)
        memset(cmap + (ip0 >> 5), 1, (((ip < pgend + 64 ? ip : pgend + 64)) >> 5) - (ip0 >> 5) + 1);
    if (!map[ip0 >> PGSH] && !(map[ip0 >> PGSH] = calloc(1, 4 << PGSH))) die("out of memory");
    map[ip0 >> PGSH][ip0 & ((1 << PGSH) - 1)] = first;
    return first;
}

/* ---------------------------------------------------------------- traps */

/* returns the new ip */
static int trace;
static u32 trap(int cause, int arg, u32 ip) {
    struct b4_trap t;
    u32 a;
    static const char *nm[] = { "?", "system call", "bad address", "illegal instruction",
                                "stack", "division by zero", "interrupt" };
    if (umode || !tvec || (!(PSW & 1) && cause != B4T_INT)) {
        fflush(stdout);
        fprintf(stderr, "\r\nb4emu: %s in %s mode: arg %x (%d) ip %x S %x A %x R %x %x %x %x\r\n",
            nm[cause], PSW & 1 ? "user" : "kernel", arg, arg, ip >> 1, r[RS], r[RA], r[0], r[1], r[2], r[3]);
        for (u32 fp = r[RA], n = 0; n < 20 && fp > 4096 && okrange(fp, 12); n++, fp = rd32(fp + 4))
            fprintf(stderr, "  from %x\r\n", rd32(fp) >> 1);
        exit(3);
    }
    if (trace) {
        /* who called whom: the frames hang together by A */
        fprintf(stderr, "[%s %d ip %x S %x A %x psw %x st %d:", nm[cause], arg, ip >> 1, r[RS], r[RA], PSW, sp);
        for (u32 fp = r[RA] ? r[RA] : r[RS], n = 0; n < 12 && fp > 4096 && okrange(fp, 12); n++, fp = rd32(fp + 4))
            fprintf(stderr, " %x", rd32(fp) >> 1);
        fprintf(stderr, "]\n");
    }
    t.cause = cause; t.arg = arg; t.ip = ip; t.sp = r[RS]; t.a = r[RA]; t.e = E;
    memcpy(t.r, r, 16); memcpy(t.f, f, 16);
    t.cf = CF; t.psw = PSW; t.ft = FT; t.nst = sp;
    a = PSW & 1 ? ksp : (u32)r[RS];
    a -= sizeof t + sp * 4;
    if (a < 4096 || a >= memsize) die("no kernel stack: %x", a);
    memcpy(mem + a, &t, sizeof t);
    memcpy(mem + a + sizeof t, st, sp * 4);
    sp = 0; r[RS] = a; r[RA] = 0; E = 0;
    PSW &= ~1;
    mapmode();
    return tvec * 2;
}
static u32 rti(void) {
    struct b4_trap t;
    u32 a = r[RS];
    if (a > memsize - sizeof t) die("rti: bad frame");
    memcpy(&t, mem + a, sizeof t);
    if ((u32)t.nst > MAXST) die("rti: bad frame at %x", a);
    memcpy(st, mem + a + sizeof t, t.nst * 4);
    sp = t.nst; r[RS] = t.sp; r[RA] = t.a; E = t.e;
    memcpy(r, t.r, 16); memcpy(f, t.f, 16);
    CF = t.cf; PSW = t.psw; FT = t.ft;
    mapmode();
    return t.ip;
}
static u32 interrupt(u32 ip) {
    static const u8 lev[] = { 0, 7, 5, 5, 5, 5, 6, 6, 6 };
    int best = 0;
    for (int d = 1; d <= B4D_TAPE; d++)
        if (pending >> d & 1 && lev[d] > (PSW >> 1) && lev[d] > lev[best]) best = d;
    if (!best) return ip;
    pending &= ~(1u << best);
    ip = trap(B4T_INT, best, ip);
    PSW = lev[best] << 1;
    return ip;
}

/* the uncommon functions work on the real stack; returns a trap cause */
static double popd(void) { double d; sp -= 2; memcpy(&d, st + sp, 8); return d; }
static void pushd(double d) { memcpy(st + sp, &d, 8); sp += 2; }
static u32 slowarg;
static int slow(int id) {
    u32 a, b, c;
    u64 q;
    double x, y;
    float g;
    static const signed char need[100] = {
        [0]=1, [1]=0, [48]=2, [49]=2, [50]=2, [51]=2, [52]=2, [54]=1, [57]=2, [58]=2,
        [59]=1, [60]=3, [61]=1, [62]=3, [63]=4, [64]=4, [65]=4, [66]=4, [67]=2,
        [68]=4, [69]=4, [70]=4, [71]=4, [72]=4, [73]=4, [74]=1, [75]=1, [76]=2,
        [77]=2, [78]=2, [79]=2, [80]=3, [81]=3, [83]=1, [91]=1, [93]=1, [94]=2,
        [95]=1, [96]=1, [97]=2 };
    if (sp < need[id] || sp > MAXST - 4) return B4T_STACK;
    if (id >= 90 && PSW & 1) return B4T_ILL;
#define MEMCK(p, n) if (!okrange(p, n)) { slowarg = p; return B4T_FAULT; }
    switch (id) {
    case 0: if (!umode && PSW & 1) return B4T_ILL; printf("top: %d\n", st[sp-1]); break;
    case 1: {
        int e = sp, s = sp;
        if (!umode && PSW & 1) return B4T_ILL;
        while (s && st[s]) s--;     /* as b4.c does it */
        sp = s;
        while (s < e) { if (st[s]) putchar(st[s]); s++; }
        putchar('\n');
        break; }
    case 2: if (!umode && PSW & 1) return B4T_ILL; poweroff(0); break;
    case 48: q = (u64)(u32)st[sp-2] * (u32)st[sp-1]; st[sp-2] = (u32)q; st[sp-1] = q >> 32; break;
    case 49: b = st[--sp]; a = st[sp-1]; c = a + b; CF = c < a; st[sp-1] = c; break;
    case 50: b = st[--sp]; a = st[sp-1]; q = (u64)a + b + CF; CF = q >> 32; st[sp-1] = (u32)q; break;
    case 51: b = st[--sp]; a = st[sp-1]; CF = a < b; st[sp-1] = a - b; break;
    case 52: b = st[--sp]; a = st[sp-1]; c = a - b - CF; CF = (u64)a < (u64)b + CF; st[sp-1] = c; break;
    case 53: st[sp++] = CF; break;
    case 54: CF = st[--sp] & 1; break;
    case 55: pushd(f[0]); break;
    case 56: pushd(f[1]); break;
    case 57: f[0] = popd(); break;
    case 58: f[1] = popd(); break;
    case 59: a = st[--sp]; MEMCK(a, 4) memcpy(&g, mem + a, 4); pushd(g); break;
    case 60: a = st[--sp]; g = (float)popd(); MEMCK(a, 4)
        bulk(a, (u8*)&g, 4); break;
    case 61: a = st[--sp]; MEMCK(a, 8) memcpy(st + sp, mem + a, 8); sp += 2; break;
    case 62: a = st[--sp]; sp -= 2; MEMCK(a, 8)
        bulk(a, (u8*)(st + sp), 8); break;
    case 63: y = popd(); x = popd(); pushd(x + y); break;
    case 64: y = popd(); x = popd(); pushd(x - y); break;
    case 65: y = popd(); x = popd(); pushd(x * y); break;
    case 66: y = popd(); x = popd(); pushd(x / y); break;
    case 67: pushd(-popd()); break;
    case 68: y = popd(); x = popd(); st[sp++] = x == y; break;
    case 69: y = popd(); x = popd(); st[sp++] = x != y; break;
    case 70: y = popd(); x = popd(); st[sp++] = x < y; break;
    case 71: y = popd(); x = popd(); st[sp++] = x <= y; break;
    case 72: y = popd(); x = popd(); st[sp++] = x > y; break;
    case 73: y = popd(); x = popd(); st[sp++] = x >= y; break;
    case 74: a = st[--sp]; pushd((i32)a); break;
    case 75: a = st[--sp]; pushd(a); break;
    case 76: b = st[--sp]; a = st[--sp]; pushd((double)(i64)((u64)b << 32 | a)); break;
    case 77: x = popd(); q = x >= 9223372036854775808.0 || x < -9223372036854775808.0 || x != x
                 ? (u64)1 << 63 : (u64)(i64)x;
        st[sp++] = (u32)q; st[sp++] = q >> 32; break;
    case 78: x = popd(); q = x >= 18446744073709551616.0 || x != x ? (u64)1 << 63
                 : x < 0 ? (u64)(i64)x : (u64)x;
        st[sp++] = (u32)q; st[sp++] = q >> 32; break;
    case 79: pushd((float)popd()); break;
    case 80: c = st[--sp]; b = st[--sp]; a = st[--sp];
        if (!c) break;
        MEMCK(a, c) MEMCK(b, c)
        bulk(a, mem + b, c); break;
    case 81: c = st[--sp]; b = st[--sp]; a = st[--sp];
        if (!c) break;
        MEMCK(a, c)
        for (u32 p = a >> 12; p <= (a + c - 1) >> 12; p++)
            if (memchr(cmap + (p << 8), 1, 256)) inval(p);
        memset(mem + a, b, c); break;
    case 83: FT = st[--sp]; break;
    case 90: break;             /* the caller does it */
    case 91: a = PSW >> 1; PSW = st[sp-1] << 1 & 14; st[sp-1] = a; break;
    case 92: idle(); break;
    case 93: st[sp-1] = portin(st[sp-1]); break;
    case 94: b = st[--sp]; a = st[--sp]; portout(b, a); break;
    case 95: tvec = st[--sp]; break;
    case 96: ksp = st[--sp]; break;
    case 97: uhi = st[--sp]; ulo = st[--sp]; if (uhi > memsize) uhi = memsize; break;
    default: return B4T_ILL;
    }
    return 0;
}

/* ------------------------------------------------------------- execution */

static void run(u32 ip) {
    static void *H[H_NUM] = {
#define X(n, e) [H_RR + B_##n] = &&rr_##n, [H_RI + B_##n] = &&ri_##n,
        BINOPS(X) CMPOPS(X)
#undef X
#define X(n, e) [H_JRR + B_##n] = &&jrr_##n, [H_JRI + B_##n] = &&jri_##n,
        CMPOPS(X)
#undef X
        [H_LEA] = &&lea, [H_LDW] = &&ldw, [H_LDB] = &&ldb, [H_LDUB] = &&ldub, [H_LDH] = &&ldh,
        [H_LDUH] = &&lduh, [H_STW] = &&stw, [H_STB] = &&stb, [H_STH] = &&sth, [H_PSH] = &&psh,
        [H_ENT] = &&ent, [H_PUSH] = &&push, [H_POPR] = &&popr, [H_DROP] = &&drop, [H_RWS] = &&rws,
        [H_SWAP] = &&swap, [H_JMP] = &&jmp, [H_JMPR] = &&jmpr, [H_JREL] = &&jrel, [H_CALL] = &&call,
        [H_CALLF] = &&callf, [H_RUN] = &&runr, [H_RET] = &&ret, [H_LOOP] = &&loop, [H_BLE] = &&ble,
        [H_DFN] = &&dfn, [H_SLOW] = &&slow_, [H_SYS] = &&sys, [H_ILL] = &&ill, [H_FAULTX] = &&faultx,
        [H_DIVCHK] = &&divchk, [H_DIVCHKI] = &&divchki
    };
    Op *o;
    u32 t, *pg;
    i32 a, b;
    int budget = 0, c;

    memcpy(hd, H, sizeof hd);
    goto enter;
#define NEXT do { o++; goto *o->h; } while (0)
#define CKRD(p, n) if (unlikely((p) - lo > span - (n))) { a = (p); goto fault; }
#define CKWR(p, n) CKRD(p, n) if (unlikely(cmap[(p) >> 4] | cmap[((p) + (n) - 1) >> 4])) \
        { inval((p) >> 12); if (((p) + (n) - 1) >> 12 != (p) >> 12) inval(((p) + (n) - 1) >> 12); }

enter:
    if (unlikely(--budget < 0)) {
        budget = 5000;
        nblocks++;
        hostpoll();
        r[RZ] = 0;
        if (pending && !umode) ip = interrupt(ip);
    }
enter1:
    if (unlikely((ip >> 1) - lo >= span)) { ip = trap(B4T_FAULT, ip >> 1, ip); goto enter1; }
    pg = map[ip >> PGSH];
    if (unlikely(!pg || !(t = pg[ip & ((1 << PGSH) - 1)]))) t = decode(ip);
    o = arena + t;
    goto *o->h;

#define X(n, e) rr_##n: a = r[o->x]; b = r[o->y]; r[o->d] = (e); NEXT; \
                ri_##n: a = r[o->x]; b = o->k; r[o->d] = (e); NEXT;
    BINOPS(X) CMPOPS(X)
#undef X
#define X(n, e) jrr_##n: a = r[o->x]; b = r[o->y]; if (e) { ip = o->t; goto enter; } NEXT; \
                jri_##n: a = r[o->x]; b = o->k; if (e) { ip = o->t; goto enter; } NEXT;
    CMPOPS(X)
#undef X
lea:  r[o->d] = (u32)r[o->x] + o->k; NEXT;
ldw:  t = (u32)r[o->x] + o->k; CKRD(t, 4) memcpy(&r[o->d], mem + t, 4); NEXT;
ldb:  t = (u32)r[o->x] + o->k; CKRD(t, 1) r[o->d] = (int8_t)mem[t]; NEXT;
ldub: t = (u32)r[o->x] + o->k; CKRD(t, 1) r[o->d] = mem[t]; NEXT;
ldh:  t = (u32)r[o->x] + o->k; CKRD(t, 2) r[o->d] = (int16_t)(mem[t] | mem[t+1] << 8); NEXT;
lduh: t = (u32)r[o->x] + o->k; CKRD(t, 2) r[o->d] = mem[t] | mem[t+1] << 8; NEXT;
stw:  t = (u32)r[o->x] + o->k; CKWR(t, 4) memcpy(mem + t, &r[o->y], 4); NEXT;
stb:  t = (u32)r[o->x] + o->k; CKWR(t, 1) mem[t] = r[o->y]; NEXT;
sth:  t = (u32)r[o->x] + o->k; CKWR(t, 2) mem[t] = r[o->y]; mem[t+1] = r[o->y] >> 8; NEXT;
psh:  t = r[RS] - 4; CKWR(t, 4) wr32(t, (u32)r[o->x] + o->k); r[RS] = t; NEXT;
ent:  r[RA] = r[RS]; r[RS] -= o->k; NEXT;
push: if (unlikely(sp >= MAXST)) goto stkerr; st[sp++] = (u32)r[o->x] + o->k; NEXT;
popr: if (unlikely(sp <= 0)) goto stkerr; r[o->d] = st[--sp]; NEXT;
drop: if (unlikely(sp <= 0)) goto stkerr; sp--; NEXT;
swap: if (unlikely(sp < 2)) goto stkerr; a = st[sp-1]; st[sp-1] = st[sp-2]; st[sp-2] = a; NEXT;
rws:  if (unlikely(sp < 1)) goto stkerr;
    a = st[--sp];
    if (a >= 0) { if (a >= sp) goto stkerr; b = st[sp-1-a]; st[sp++] = b; }
    else { if (sp < 1) goto stkerr; b = st[--sp]; if (-(i64)a > sp) goto stkerr; st[sp+a] = b; }
    NEXT;
divchk: if (unlikely(!r[o->y])) { ip = trap(B4T_DIV, 0, o->ip); goto enter1; } NEXT;
divchki: if (unlikely(!o->k)) { ip = trap(B4T_DIV, 0, o->ip); goto enter1; } NEXT;

jmp:  ip = o->t; goto enter;
jmpr: ip = (u32)r[o->x] * 2; if ((u32)r[o->x] >= memsize) { a = r[o->x]; goto fault; } goto enter;
jrel: ip = (o->k + (o->y ? -r[o->x] : r[o->x])) * 2; goto enter;
ble:  if (r[o->x] <= 0) { ip = o->t; goto enter; } NEXT;
loop: if (r[RA]) { if (!o->k) goto ill; r[RA]--; ip = o->t; goto enter; } NEXT;

#define FRAME(retip) t = r[RS] - 12; CKWR(t, 12) wr32(t, retip); wr32(t+4, r[RA]); wr32(t+8, E); r[RS] = t; r[RA] = 0
call: FRAME(o->k); E = 0; ip = o->t; goto enter;
runr: a = r[o->x];
    if ((u32)a >= B4_NUSER) {
        if ((u32)a >= memsize) goto fault;
        FRAME(o->t); E = 0; ip = (u32)a * 2; goto enter;
    }
    if (a < B4_NFUNC && a >= 0 && !(FT && okrange(FT + a * 8, 8) && rd32(FT + a * 8 + 4))) {
        /* a predefined function by number */
        t = (o->t + 1) >> 1;     /* these are relative to the code */
        if (a == F_jf || a == F_jb) {
            if (sp < 1) goto stkerr;
            b = st[--sp];
            ip = (a == F_jf ? t + b : t - b) * 2;
            goto enter;
        }
        if (a == F_gip) {
            if (sp >= MAXST) goto stkerr;
            st[sp++] = t; ip = o->t;
            goto enter;
        }
        ns = 0; lastop = 0;
        if (nop > NARENA - 4096) inval_all();
        c = nop;
        {
            /* "0dddA A" then on */
            u32 sv = fetchlim, at = memsize * 2 - 16, back = o->t;
            u8 old[8];
            memcpy(old, mem + memsize - 8, 8);
            mem[memsize-8] = 0 | (a / 100) << 4; mem[memsize-7] = (a / 10 % 10) | (a % 10) << 4;
            mem[memsize-6] = 0x0A | 0xA0; mem[memsize-5] = 0xBB;
            { u32 l = lo, s = span; lo = 0; span = memsize; decode(at); lo = l; span = s; }
            memcpy(mem + memsize - 8, old, 8);
            fetchlim = sv;
            for (Op *p = arena + c; p < arena + nop; p++) {
                p->ip = o->ip;
                if (p->h == hd[H_RET]) { p->h = hd[H_JMP]; p->t = back; }
                else if (p->h == hd[H_SLOW] || p->h == hd[H_SYS]) p->t = back;
            }
            inval((memsize - 1) >> 12);
        }
        o = arena + c;
        goto *o->h;
    }
    b = a; t = o->t; goto user;
callf: b = o->k; t = o->t;
user: {
        u32 ret = t, s, e;
        if (!FT) goto ill;
        CKRD(FT + b * 8, 8)
        s = rd32(FT + b * 8); e = rd32(FT + b * 8 + 4);
        if (!e) goto ill;
        FRAME(ret); E = e; ip = s; goto enter;
    }
ret:  t = r[RS]; CKRD(t, 12)
    ip = rd32(t); r[RA] = rd32(t+4); E = rd32(t+8); r[RS] = t + 12;
    goto enter;
dfn:  if (E == o->t - 1) goto ret;
    if (sp < 1) goto stkerr;
    b = st[--sp];
    if ((u32)b >= B4_NUSER || !FT) goto ill;
    {
        u32 s = o->t, e = s;
        i32 junk;
        fetchlim = lo + span;
        for (;; ) {
            if (e >> 1 >= fetchlim) goto ill;
            c = NIB(e);
            if (c == C_DFN) break;
            e++;
            if (c == C_BCD && !rdnum(&e, &junk)) goto ill;
        }
        CKWR(FT + b * 8, 8)
        /* code that was translated with another definition is forgotten */
        c = PSW & 1;
        if (b >= B4_NFUNC || shadow[c][b].s != s || shadow[c][b].e != e) {
            if (leaned[c]) inval_all(), leaned[0] = leaned[1] = 0;
            if (b < B4_NFUNC) shadow[c][b].s = s, shadow[c][b].e = e;
        }
        wr32(FT + b * 8, s); wr32(FT + b * 8 + 4, e);
        ip = e + 1;
        goto enter;
    }
slow_: c = slow(o->k);
    if (unlikely(c)) { ip = trap(c, c == B4T_FAULT ? slowarg : (u32)o->k, o->ip); goto enter1; }
    if (o->k >= 80 && o->k < 98) {
        if (o->k == 90) { r[RZ] = 0; ip = rti(); budget = budget > 0 && pending ? 0 : budget; goto enter; }
        ip = o->t;
        if (o->k == 91 || o->k == 92) budget = 0;
        goto enter;
    }
    NEXT;
sys:  if (sp < 1) goto stkerr;
    a = st[--sp];
    if (umode) { if (hostsys(a)) return; ip = o->t; goto enter; }
    ip = trap(B4T_SYS, a, o->t);
    goto enter1;
ill:  ip = trap(B4T_ILL, 0, o->ip); goto enter1;
stkerr: sp = 0; ip = trap(B4T_STACK, 0, o->ip); goto enter1;
faultx: a = o->k;
fault: ip = trap(B4T_FAULT, a, o->ip); goto enter1;
}

/* ----------------------------------------------------------------- main */

static u32 loadprog(FILE *fp, const char *name, u32 *brk) {
    struct b4_exec h;
    if (fread(&h, sizeof h, 1, fp) != 1 || h.magic != B4_MAGIC) die("%s: not a b4 program", name);
    if (h.base + h.text + h.data + h.bss > memsize
        || fread(mem + h.base, 1, h.text + h.data, fp) != h.text + h.data) die("%s: too big or truncated", name);
    *brk = h.base + h.text + h.data + h.bss;
    return h.entry;
}
static FILE *openunit(int u, const char *name) {
    FILE *fp = fopen(name, "r+b");
    if (!fp) die("cannot open %s for reading and writing", name);
    fseek(fp, 0, SEEK_END);
    unitn[u] = ftell(fp) / 512;
    rewind(fp);
    return unitf[u] = fp;
}
static void usage(void) {
    fprintf(stderr,
        "usage: b4emu [options] root.dsk [usr.dsk]\n"
        "       b4emu [-m mb] -u prog.b4 [args...]\n"
        "  -k file   kernel to run; default is the one in the boot area of root.dsk\n"
        "  -t n file dectape n (0-7) is this file; a blank one is made if it is missing\n"
        "  -r file   paper tape in the reader\n"
        "  -p file   paper tape punch output\n"
        "  -s        start single user\n"
        "  -c        call functions defined with `:' as they are, no short cuts\n"
        "  -m mb     memory size, default 32\n"
        "ctrl-e stops the machine, ctrl-c is the interrupt key\n");
    exit(1);
}

int main(int argc, char **argv) {
    const char *kern = 0;
    char *prog = 0;
    int i, nd = 0;
    u32 entry, brk;
    char *tapes[8] = {0}, *disks[2] = {0};

    for (i = 1; i < argc && argv[i][0] == '-'; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-u") && i + 1 < argc) { prog = argv[++i]; break; }
        else if (!strcmp(o, "-m") && i + 1 < argc) memsize = atoi(argv[++i]) << 20;
        else if (!strcmp(o, "-k") && i + 1 < argc) kern = argv[++i];
        else if (!strcmp(o, "-t") && i + 2 < argc) { int n = atoi(argv[++i]) & 7; tapes[n] = argv[++i]; }
        else if (!strcmp(o, "-r") && i + 1 < argc) { if (!(pptin = fopen(argv[++i], "rb"))) die("no %s", argv[i]); }
        else if (!strcmp(o, "-p") && i + 1 < argc) { if (!(pptout = fopen(argv[++i], "wb"))) die("no %s", argv[i]); }
        else if (!strcmp(o, "-d")) trace = 1;
        else if (!strcmp(o, "-c")) plain = 1;
        else if (!strcmp(o, "-s")) switches = 073700;
        else usage();
    }
    if (memsize < 4u << 20 || memsize > 512u << 20) die("memory: 4 to 512 megabytes");
    mem = calloc(1, memsize + 16);
    cmap = calloc(1, (memsize >> 4) + 1024);
    map = calloc((memsize >> 12) + 2, sizeof *map);
    arena = malloc((size_t)NARENA * sizeof *arena);
    if (!mem || !cmap || !map || !arena) die("out of memory");
    t0 = now();
    nexttick = t0;

    if (prog) {
        FILE *fp = fopen(prog, "rb");
        int n = argc - i, k;
        u32 s, p;
        if (!fp) die("cannot open %s", prog);
        umode = 1; PSW = 1; ulo = B4_CORE; uhi = memsize - 64;
        entry = loadprog(fp, prog, &brk);
        fclose(fp);
        brk0 = brk;
        s = uhi;
        for (k = n - 1; k >= 0; k--) { size_t l = strlen(argv[i+k]) + 1; s -= l; memcpy(mem + s, argv[i+k], l); }
        p = s; s &= ~3u;
        s -= 4 * (n + 2);
        wr32(s, n);
        for (k = 0; k < n; k++) { wr32(s + 4 + 4*k, p); p += strlen(argv[i+k]) + 1; }
        wr32(s + 4 + 4*n, 0);
        r[RS] = s;
        mapmode();
#ifdef _WIN32
        _setmode(0, O_BINARY); _setmode(1, O_BINARY); _setmode(2, O_BINARY);
#endif
        batch = 1; ineof = 1;
        run(entry * 2);
        fflush(stdout);
        return ucode & 255;
    }

    for (; i < argc; i++) { if (nd == 2) usage(); disks[nd++] = argv[i]; }
    if (!nd) usage();
    for (i = 0; i < nd; i++) openunit(i, disks[i]);
    for (i = 0; i < 8; i++) if (tapes[i]) {
        FILE *fp = fopen(tapes[i], "rb");
        if (!fp && (fp = fopen(tapes[i], "wb"))) {      /* a blank tape */
            static char z[512];
            int n = 2312;   /* four times a real one: the programs are bigger */
            while (n--) fwrite(z, 512, 1, fp);
        }
        if (fp) fclose(fp);
        openunit(2 + i, tapes[i]);
    }
    if (kern) {
        FILE *fp = fopen(kern, "rb");
        if (!fp) die("cannot open %s", kern);
        entry = loadprog(fp, kern, &brk);
        fclose(fp);
    } else {
        /* the last block names the first block of the kernel, as the
           boot rom of 1971 looked at the top of the drum */
        u32 b[2];
        fseek(unitf[0], (unitn[0] - 1) * 512L, SEEK_SET);
        if (fread(b, 8, 1, unitf[0]) != 1 || b[0] != 0x62347531) die("%s: no kernel in it, use -k", disks[0]);
        fseek(unitf[0], b[1] * 512L, SEEK_SET);
        entry = loadprog(unitf[0], disks[0], &brk);
    }
    tty_init();
    PSW = 14; r[RS] = 0xF0000;
    mapmode();
    run(entry * 2);
    return 0;
}
