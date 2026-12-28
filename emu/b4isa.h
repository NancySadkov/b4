/* b4isa.h -- the b4 machine: opcodes and predefined functions
   Shared by the emulator, the compiler and the disassembler.

   The sixteen opcodes are those of b4.c and are not changed.  Everything
   a real machine needs on top (memory, traps, devices) is a predefined
   function, called with `.' exactly like top, say and hlt.

   What can be put together from these is not in the machine: B4_DEFS has
   it, written in b4, and each program defines it once, with `:', when it
   starts (lib/ops.c).  A definition comes before a predefined function
   with the same id. */

#ifndef B4ISA_H
#define B4ISA_H

enum {
    C_BCD, C_ADD, C_SUB, C_MUL, C_RWS, C_RDA, C_STA, C_POP,
    C_SWP, C_DFN, C_RUN, C_RET, C_JAO, C_JAC, C_JBO, C_JBC
};
#define BCD_N 10  /* ends a number */
#define BCD_P 11  /* ends a number that has a leading 1 */

/* X(id, name): stack effect, top of the stack is on the right */
#define B4_FUNCS(X) \
  X( 0, top)  /* v -- v      print v */ \
  X( 1, say)  /* 0 c.. --    print string */ \
  X( 2, hlt)  /* --          stop */ \
  X( 3, _entry) \
  /* the calls with ids below 20 are the short ones, so these are here */ \
  X( 4, g0)   /* -- R0 */ \
  X( 5, g1) \
  X( 6, ldw)  /* p -- v      load 32 bit word */ \
  X( 7, stw)  /* v p --      store word */ \
  X( 8, psh)  /* v --        S -= 4, store v at S */ \
  X( 9, adj)  /* n --        S += n */ \
  X(10, s0)   /* v --        R0 = v */ \
  X(16, jb)   /* n --        jump n bytes backward */ \
  X(17, jf)   /* n --        jump n bytes forward */ \
  X(20, jmp)  /* p --        jump to p */ \
  X(21, ent)  /* n --        A = S, S -= n: enter a C function */ \
  X(22, gsp)  /* -- S */ \
  X(23, ssp)  /* v --        S = v */ \
  X(24, ldub) X(25, ldh) X(26, lduh) X(27, sth) \
  X(28, and)  X(29, or)  X(30, xor) \
  X(31, shl)  X(32, shr) X(33, sar)  /* v n -- v */ \
  X(34, div)  X(35, mod) X(36, udiv) X(37, umod) \
  X(48, umull) /* a b -- lo hi */ \
  X(49, addc) /* a b -- a+b  sets C */ \
  X(50, adde) /* a b -- a+b+C */ \
  X(51, subc) /* a b -- a-b  sets C */ \
  X(52, sube) /* a b -- a-b-C */ \
  X(53, gcf)  /* -- C */ \
  X(54, scf)  /* v --        C = v */ \
  /* floating point: a double takes two cells, low word first */ \
  X(55, gf0) X(56, gf1) X(57, sf0) X(58, sf1) \
  X(59, ldf) X(60, stf) X(61, ldd) X(62, std) \
  X(63, fadd) X(64, fsub) X(65, fmul) X(66, fdiv) X(67, fneg) \
  X(68, feq) X(69, fne) X(70, flt) X(71, fle) X(72, fgt) X(73, fge) \
  X(74, itof) X(75, utof) X(76, ltof) X(77, ftol) X(78, ftou) X(79, frnd) \
  X(80, mcpy) /* dst src n --  copy bytes, overlap is fine */ \
  X(81, mset) /* dst c n --    fill bytes */ \
  X(82, sys)  /* n --        system call n, arguments at A+12 */ \
  X(83, sft)  /* p --        table of functions defined with `:' */ \
  X(84, gip)  /* -- p        address of the next byte of code */ \
  X(85, ldb)  /* p -- v      load signed byte */ \
  X(86, stb)  /* v p -- */ \
  X(87, s1) X(88, g2) X(89, g3) X(98, s2) X(99, s3) \
  /* privileged */ \
  X(90, rti)  /* --          return from trap, frame at S */ \
  X(91, spl)  /* n -- old    set the processor priority */ \
  X(92, wai)  /* --          wait for an interrupt */ \
  X(93, in)   /* port -- v */ \
  X(94, out)  /* v port -- */ \
  X(95, svec) /* p --        trap vector */ \
  X(96, sksp) /* p --        kernel stack used by traps from user mode */ \
  X(97, sulim) /* lo hi --   bounds of user memory */

/* X(id, name, body).  A is 0 when a function starts, so `?' there is a
   short 0, and a `]' that is reached goes on. */
#define B4_DEFS(X) \
  /* comparisons: a b -- 0 or 1 */ \
  X( 38, eq,   "-[?@]1") \
  X( 39, ne,   "-[1@]?") \
  X( 44, ult,  ".subc!.gcf") \
  X( 46, ugt,  ",.ult") \
  X( 47, uge,  ".ult.not") \
  X( 45, ule,  ",.ult.not") \
  X( 40, lt,   "2147483648+,2147483648+.ugt") \
  X( 42, gt,   ",.lt") \
  X( 43, ge,   ".lt.not") \
  X( 41, le,   ",.lt.not") \
  X(100, not,  "[?@]1")               /* v -- 1 if it is 0 */ \
  X(101, bool, "[1@]?") \
  X(102, xb,   "24.shl 24.sar")       /* extend the sign of a byte */ \
  X(103, xh,   "16.shl 16.sar") \
  /* load and store.  Those with a t leave a copy: v -- v */ \
  X( 11, t0,   ".s0.g0") \
  X( 12, w0,   ".ldw.s0")             /* p --      R0 = *p */ \
  X( 13, w0t,  ".ldw.s0.g0") \
  X( 14, l0,   "-.ldw.s0")            /* n A --    R0 = local n */ \
  X( 15, l0t,  "-.ldw.s0.g0") \
  X( 18, p0,   "+.ldw.s0")            /* A n --    R0 = argument n */ \
  X( 19, p0t,  "+.ldw.s0.g0") \
  X(104, w1,   ".ldw.s1") \
  X(105, l1,   "-.ldw.s1") \
  X(106, p1,   "+.ldw.s1") \
  X(107, m0,   "-.g0,.stw")           /* n A --    local n = R0 */ \
  X(108, q0,   "+.g0,.stw") \
  X(109, b0,   ".ldub.s0") \
  X(110, c0,   ".ldb.s0")

#define B4_NFUNC 128   /* the ids below this one are taken */
#define B4_NUSER 1024  /* ids below this one may be defined with `:', if the
                          table given to sft has room for them */

enum {
#define X(id, name) F_##name = id,
    B4_FUNCS(X)
#undef X
#define X(id, name, body) F_##name = id,
    B4_DEFS(X)
#undef X
    F_
};

/* A call (`.' on an id >= B4_NUSER) runs the code at that byte address.
   It pushes three words at S: return ip (in nibbles), A, E.  `@' pops them.
   E is the end of the running `:' function, 0 in ordinary code. */
#define B4_FRAME 12

/* trap frame, pushed on the kernel stack; the data stack follows it */
struct b4_trap {
    int cause;      /* B4T_... */
    int arg;        /* system call number, bad address or device */
    unsigned ip;    /* in nibbles */
    unsigned sp;
    int a;
    unsigned e;
    int r[4];
    int f[4];
    int cf;
    int psw;        /* bit 0: user mode, bits 1..3: priority */
    unsigned ft;
    int nst;
};
enum { B4T_SYS = 1, B4T_FAULT, B4T_ILL, B4T_STACK, B4T_DIV, B4T_INT };

/* interrupting devices, in b4_trap.arg; the priority is fixed */
enum { B4D_CLOCK = 1, B4D_TTYI, B4D_TTYO, B4D_PPTI, B4D_PPTO, B4D_DRUM,
       B4D_DISK, B4D_TAPE };

/* ports */
enum {
    P_TTYSTAT = 1,  /* in: 1 = a character is waiting */
    P_TTYDATA,      /* in/out: console character */
    P_PPTSTAT,      /* in: 1 = character ready, 2 = end of tape or no tape */
    P_PPTDATA,      /* in/out: paper tape */
    P_UNIT,         /* 0 drum, 1 disk, 2..9 dectape, 16 swap */
    P_BLOCK,        /* block number, 512 bytes */
    P_ADDR,         /* memory address */
    P_COUNT,        /* bytes */
    P_CMD,          /* out: 1 read, 2 write; in: status, 0 = fine */
    P_NBLK,         /* in: number of blocks of the unit */
    P_POWER,        /* out: stop the machine */
    P_MEM,          /* in: memory size */
    P_LINE,         /* select one of the lines tty0..7 */
    P_LSTAT,        /* in: 1 character waiting, 2 carrier */
    P_LDATA,        /* in/out: character */
    P_SWITCH        /* in: console switches */
};

/* executable: eight words, then text, data, symbols */
#define B4_MAGIC 0407
struct b4_exec {
    unsigned magic, text, data, bss, syms, entry, base, unused;
};
struct b4_nlist {
    char name[16];
    int type;       /* 2 text, 3 data, 4 bss, 1 absolute; +040 global */
    unsigned value;
};

#define B4_CORE   0x100000  /* user programs start here */

#endif
