/*
 *  b4 code generator for TCC
 *
 *  b4 is a stack machine with sixteen 4 bit opcodes (see ../b4.c and
 *  ../emu/b4isa.h).  Values are computed on its data stack and kept in the
 *  registers R0-R3 and F0-F1 between operations; register A, which b4 saves
 *  across calls, is the frame pointer.
 *
 *  Code is emitted in whole bytes: every sequence is collected as nibbles
 *  and, when their number is odd, its last number gets a leading zero.
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2 of the License, or (at your option) any later version.
 */

#ifdef TARGET_DEFS_ONLY

/* number of available registers */
#define NB_REGS         6

#define RC_INT     0x0001 /* generic integer register */
#define RC_FLOAT   0x0002 /* generic float register */
#define RC_R0      0x0004
#define RC_R1      0x0008
#define RC_R2      0x0010
#define RC_R3      0x0020
#define RC_F0      0x0040
#define RC_F1      0x0080

#define RC_IRET    RC_R0
#define RC_IRE2    RC_R1
#define RC_FRET    RC_F0

enum { TREG_R0 = 0, TREG_R1, TREG_R2, TREG_R3, TREG_F0, TREG_F1 };

#define REG_IRET TREG_R0
#define REG_IRE2 TREG_R1
#define REG_FRET TREG_F0

/* parameters are pushed, so the last one is evaluated first */
#define INVERT_FUNC_PARAMS

#define PTR_SIZE 4
#define LDOUBLE_SIZE  8
#define LDOUBLE_ALIGN 4
#define MAX_ALIGN     8
#define PROMOTE_RET

ST_FUNC void b4_label(void);

/******************************************************/
#else /* ! TARGET_DEFS_ONLY */
/******************************************************/
#define USING_GLOBALS
#include "tcc.h"
#include "b4isa.h"

ST_DATA const char * const target_machine_defs =
    "__b4__\0"
    ;

ST_DATA const int reg_classes[NB_REGS] = {
    RC_INT | RC_R0, RC_INT | RC_R1, RC_INT | RC_R2, RC_INT | RC_R3,
    RC_FLOAT | RC_F0, RC_FLOAT | RC_F1,
};

static int func_sub_sp_offset;
ST_DATA int b4_cmp_r;
static int cmp_const;     /* second operand of a comparison, if constant */
#define CMP_CONST 16

ST_FUNC void g(int c)
{
    int ind1;
    if (nocode_wanted)
        return;
    ind1 = ind + 1;
    if (ind1 > cur_text_section->data_allocated)
        section_realloc(cur_text_section, ind1);
    cur_text_section->data[ind] = c;
    ind = ind1;
}

ST_FUNC void o(unsigned int c)
{
    tcc_error("internal error: o()");
}

/* ------------------------------------------------- the nibble buffer */

static unsigned char nb[4096];
static int nn;            /* nibbles in nb */
static int npad;          /* where the last flexible number starts */
static int lastfn, lastnn; /* the last function called, and nn after it */
static int tee_ind = -1;  /* here R0 was stored by a function with a twin */

static void n1(int c)
{
    nb[nn++] = c;
}

static void num(unsigned v)
{
    unsigned char d[12];
    int n = 0;
    npad = nn;
    n1(C_BCD);
    do d[n++] = v % 10; while (v /= 10);
    if (d[n-1] > 1)
        n1(d[--n]);
    else if (d[n-1] == 0)
        --n;
    else {
        for (--n; n; ) n1(d[--n]);
        n1(BCD_P);
        return;
    }
    while (n) n1(d[--n]);
    n1(BCD_N);
}

static void fn(int id)
{
    num(id);
    n1(C_RUN);
    lastfn = id, lastnn = nn;
}

/* push a register.  When the code just before this stored R0 with s0, w0,
   l0 or p0, that becomes t0, w0t, l0t or p0t, which leave the value: their
   ids differ in the last digit only. */
static void get(int r)
{
    static const unsigned char f[] = { F_g0, F_g1, F_g2, F_g3 };
    if (r == 0 && nn == 0 && ind == tee_ind && !nocode_wanted) {
        cur_text_section->data[ind - 2] += 0x10;
        tee_ind = -1;
        return;
    }
    fn(f[r]);
}

static void put(int r)
{
    static const unsigned char f[] = { F_s0, F_s1, F_s2, F_s3 };
    fn(f[r]);
}

/* somebody may jump here */
ST_FUNC void b4_label(void)
{
    tee_ind = -1;
}

/* a constant */
static void cst(int v)
{
    if (v < 0 && v > -100000000)
        num(-v), num(0), n1(C_SUB);
    else
        num(v);
}

/* a number with a fixed count of digits, to be patched */
static void fix(int v, int digits)
{
    int i;
    n1(C_BCD);
    nn += digits;
    for (i = 1; i <= digits; i++) nb[nn-i] = v % 10, v /= 10;
    n1(BCD_N);
    npad = -1;      /* numbers before this one must not grow */
}

/* address of a symbol plus c */
static void symaddr(Sym *sym, int c)
{
    if (!nocode_wanted)
        greloc(cur_text_section, sym, ind + nn / 2, nn & 1 ? R_B4_N7O : R_B4_N7);
    c %= 10000000;
    if (c < 0)
        c += 10000000;
    fix(c, 7);
}

ST_FUNC void b4_flush(void)
{
    int i, tee = nn && lastnn == nn && (lastfn == F_s0 || lastfn == F_w0
                                       || lastfn == F_l0 || lastfn == F_p0);
    if (nn)
        tee_ind = -1;
    if (nn & 1) {
        if (npad < 0) {   /* no number to stretch: 0! */
            n1(C_BCD), n1(BCD_N), n1(C_POP);
        } else {
            int e = npad + 1;
            while (nb[e] < 10)
                e++;
            if (nb[e] == BCD_P)
                nb[e] = BCD_N, i = 1;   /* the implied 1 is spelled out */
            else
                i = 0;
            memmove(nb + npad + 2, nb + npad + 1, nn - npad - 1);
            nb[npad + 1] = i;
            nn++;
        }
    }
    for (i = 0; i < nn; i += 2)
        g(nb[i] | nb[i+1] << 4);
    nn = 0, npad = -1, lastnn = -1;
    if (tee && !nocode_wanted)
        tee_ind = ind;
}
#define fl b4_flush

/* ------------------------------------------------------------- jumps

   Jumps take six bytes, "0dddddd. jf", conditional ones seven,
   "[0dddddd. jf]", and are relative to their end.  Until its target is
   known the digits link a jump to the previous one in the chain; the link
   is relative too, modulo a million. */

#define NJ 1000000

static int jsite(int t, unsigned char **p)
{
    *p = cur_text_section->data + t;
    return (**p & 15) == C_JAO ? 2 : 1;
}

static int getn(unsigned char *p, int i)
{
    return i & 1 ? p[i >> 1] >> 4 : p[i >> 1] & 15;
}

static void putn(unsigned char *p, int i, int v)
{
    p += i >> 1;
    *p = i & 1 ? (*p & 15) | v << 4 : (*p & 0xf0) | v;
}

static int get6(int t)
{
    unsigned char *p;
    int i = jsite(t, &p), n = 6, v = 0;
    while (n--)
        v = v * 10 + getn(p, i++);
    return v;
}

static void set6(int t, int v)
{
    unsigned char *p;
    int i = jsite(t, &p) + 6, n = 6;
    while (n--)
        putn(p, --i, v % 10), v /= 10;
}

static int get_link(int t)
{
    int v = get6(t);
    if (!v)
        return 0;
    return t + (v >= NJ / 2 ? v - NJ : v);
}

static void set_link(int t, int next)
{
    int v = next ? next - t : 0;
    if (v <= -NJ/2 || v >= NJ/2)
        tcc_error("function too big");
    set6(t, v < 0 ? v + NJ : v);
}

/* output a symbol and patch all jumps to it */
ST_FUNC void gsym_addr(int t, int a)
{
    unsigned char *p;
    if (t && a == ind)
        b4_label();
    while (t) {
        int n = get_link(t), i = jsite(t, &p), d = a - (t + 5 + i);
        if (d <= -NJ || d >= NJ)
            tcc_error("function too big");
        putn(p, i + 8, (d < 0 ? F_jb : F_jf) - 10);
        set6(t, d < 0 ? -d : d);
        t = n;
    }
}

static int jump(int cond, int t)
{
    int s = ind;
    if (nocode_wanted)
        return t;
    if (cond)
        n1(C_JAO);
    fix(0, 6);
    n1(C_BCD), n1(F_jf - 10), n1(BCD_P), n1(C_RUN);
    if (cond)
        n1(C_JAC);
    fl();
    set_link(s, t);
    return s;
}

ST_FUNC int gjmp(int t)
{
    return jump(0, t);
}

ST_FUNC void gjmp_addr(int a)
{
    gsym_addr(jump(0, 0), a);
}

ST_FUNC int gjmp_append(int n, int t)
{
    if (n) {
        int last = n, next;
        while ((next = get_link(last)))
            last = next;
        set_link(last, t);
        t = n;
    }
    return t;
}

static int cmpfn(int op)
{
    switch (op) {
    case TOK_EQ: return F_eq;
    case TOK_NE: return F_ne;
    case TOK_LT: return F_lt;
    case TOK_LE: return F_le;
    case TOK_GT: return F_gt;
    case TOK_GE: return F_ge;
    case TOK_ULT: return F_ult;
    case TOK_ULE: return F_ule;
    case TOK_UGT: return F_ugt;
    case TOK_UGE: return F_uge;
    }
    tcc_error("internal error: comparison %x", op);
    return 0;
}

/* push the truth value of a comparison */
static void cmpval(int op, int regs, int forjump)
{
    get(regs & 3);
    if (regs & CMP_CONST) {
        if (cmp_const == 0 && (op == TOK_NE || op == TOK_EQ)) {
            if (op == TOK_EQ)
                fn(F_not);
            else if (!forjump)
                fn(F_bool);
            return;
        }
        cst(cmp_const);
    } else
        get(regs >> 2 & 3);
    if (forjump && op == TOK_NE) {
        n1(C_SUB);
        return;
    }
    fn(cmpfn(op));
}

ST_FUNC int gjmp_cond(int op, int t)
{
    if (nocode_wanted)
        return t;
    cmpval(op, vtop->cmp_r, 1);
    fl();
    return jump(1, t);
}

/* ---------------------------------------------------- loads and stores */

/* address of a local */
static void localaddr(int c)
{
    if (c < 0)
        num(-c), n1(C_STA), n1(C_SUB);
    else {
        n1(C_STA);
        if (c)
            num(c), n1(C_ADD);
    }
}

/* push the address an lvalue refers to, or the value of an rvalue */
static void pushaddr(SValue *sv)
{
    int v = sv->r & VT_VALMASK, c = sv->c.i;
    if (v == VT_LLOCAL)
        localaddr(c), fn(F_ldw);
    else if (v == VT_LOCAL)
        localaddr(c);
    else if (v == VT_CONST) {
        if (sv->r & VT_SYM)
            symaddr(sv->sym, c);
        else
            cst(c);
    } else
        get(v);
}

/* function that loads something of type t */
static int loadfn(int t)
{
    switch (t & VT_BTYPE) {
    case VT_BYTE: return t & VT_UNSIGNED ? F_ldub : F_ldb;
    case VT_BOOL: return F_ldub;
    case VT_SHORT: return t & VT_UNSIGNED ? F_lduh : F_ldh;
    }
    return F_ldw;
}

ST_FUNC void load(int r, SValue *sv)
{
    int v = sv->r & VT_VALMASK, bt = sv->type.t & VT_BTYPE, t;

    if (sv->r & VT_LVAL) {
        if (r <= TREG_R1 && loadfn(sv->type.t) == F_ldw) {
            int c = sv->c.i;
            if (v == VT_LOCAL && c < 0)
                num(-c), n1(C_STA), fn(r ? F_l1 : F_l0);
            else if (v == VT_LOCAL && c > 0)
                n1(C_STA), num(c), fn(r ? F_p1 : F_p0);
            else
                pushaddr(sv), fn(r ? F_w1 : F_w0);
            fl();
            return;
        }
        pushaddr(sv);
        if (r == TREG_R0 && loadfn(sv->type.t) == F_ldub)
            fn(F_b0);
        else if (r == TREG_R0 && loadfn(sv->type.t) == F_ldb)
            fn(F_c0);
        else if (r >= TREG_F0) {
            fn(bt == VT_FLOAT ? F_ldf : F_ldd);
            fn(F_sf0 + r - TREG_F0);
        } else {
            fn(loadfn(sv->type.t));
            put(r);
        }
    } else if (v == VT_CMP) {
        cmpval(sv->cmp_op, sv->cmp_r, 0);
        put(r);
    } else if (v == VT_JMP || v == VT_JMPI) {
        int c = sv->c.i;
        t = v & 1;
        num(t), put(r), fl();
        v = gjmp(0);
        gsym(c);
        num(t ^ 1), put(r), fl();
        gsym(v);
    } else if (r >= TREG_F0) {
        if (v == r)
            return;
        fn(F_gf0 + v - TREG_F0), fn(F_sf0 + r - TREG_F0);
    } else {
        if (v == r)
            return;
        pushaddr(sv);
        put(r);
    }
    fl();
}

ST_FUNC void store(int r, SValue *sv)
{
    int bt = sv->type.t & VT_BTYPE;
    int v = sv->r & VT_VALMASK;

    if (v == VT_CONST || v == VT_LOCAL || (sv->r & VT_LVAL)) {
        if (r >= TREG_F0) {
            fn(F_gf0 + r - TREG_F0);
            pushaddr(sv);
            fn(bt == VT_FLOAT ? F_stf : F_std);
        } else if (r == TREG_R0 && v == VT_LOCAL && sv->c.i && tee_ind != ind
                   && bt != VT_BYTE && bt != VT_BOOL && bt != VT_SHORT) {
            if ((int)sv->c.i < 0)
                num(-(int)sv->c.i), n1(C_STA), fn(F_m0);
            else
                n1(C_STA), num(sv->c.i), fn(F_q0);
        } else {
            get(r);
            pushaddr(sv);
            fn(bt == VT_BYTE || bt == VT_BOOL ? F_stb : bt == VT_SHORT ? F_sth : F_stw);
        }
    } else if (v != r) {
        if (r >= TREG_F0)
            fn(F_gf0 + r - TREG_F0), fn(F_sf0 + v - TREG_F0);
        else
            get(r), put(v);
    }
    fl();
}

/* can this be pushed without going through a register? */
static int direct(SValue *sv)
{
    int v = sv->r & VT_VALMASK, bt = sv->type.t & VT_BTYPE;
    if (sv->r & ~(VT_VALMASK | VT_LVAL | VT_SYM | VT_NONCONST))
        return 0;
    if (sv->type.t & VT_BITFIELD)
        return 0;
    if (v == VT_CMP || v == VT_JMP || v == VT_JMPI)
        return 0;
    if (sv->r & VT_LVAL)
        return bt == VT_INT || bt == VT_PTR;
    return v < TREG_F0 || v == VT_CONST || v == VT_LOCAL;
}

static void pushval(SValue *sv)
{
    pushaddr(sv);
    if (sv->r & VT_LVAL)
        fn(loadfn(sv->type.t));
}

/* may the result of an operation go to the register of this operand? */
static int reusable(SValue *sv)
{
    int r = sv->r & VT_VALMASK;
    SValue *p;
    if (r >= TREG_F0)
        return 0;
    for (p = vstack; p < vtop - 1; p++)
        if ((p->r & VT_VALMASK) == r || p->r2 == r)
            return 0;
    return 1;
}

/* --------------------------------------------------------------- calls */

static void call_or_jmp(int id)
{
    if ((vtop->r & (VT_VALMASK|VT_LVAL|VT_SYM)) == (VT_CONST|VT_SYM)) {
        symaddr(vtop->sym, vtop->c.i);
    } else if (direct(vtop)) {
        pushval(vtop);
    } else {
        int r = gv(RC_INT);
        get(r);
    }
    if (id)
        fn(id);
    else
        n1(C_RUN);
    fl();
}

/* structures are always returned through a pointer */
ST_FUNC int gfunc_sret(CType *vt, int variadic, CType *ret, int *ret_align, int *regsize)
{
    *ret_align = 1;
    return 0;
}

ST_FUNC void gfunc_call(int nb_args)
{
    int size, align, r, args_size, i;

    save_regs(nb_args + 1);
    args_size = 0;
    for (i = 0; i < nb_args; i++) {
        int bt = vtop->type.t & VT_BTYPE;
        if (bt == VT_STRUCT) {
            size = type_size(&vtop->type, &align);
            size = (size + 3) & ~3;
            cst(-size), fn(F_adj), fl();
            r = get_reg(RC_INT);
            fn(F_gsp), put(r), fl();
            vset(&vtop->type, r | VT_LVAL, 0);
            vswap();
            vstore();
        } else if (is_float(vtop->type.t)) {
            size = bt == VT_FLOAT ? 4 : 8;
            r = gv(RC_FLOAT);
            /* printf may need to know how to print it: see lib/dtoa.c */
            if (!nocode_wanted && !find_elf_sym(symtab_section, "__fltused"))
                put_elf_sym(symtab_section, 0, 0, ELFW(ST_INFO)(STB_GLOBAL, STT_NOTYPE),
                    0, SHN_UNDEF, "__fltused");
            cst(-size), fn(F_adj);
            fn(F_gf0 + r - TREG_F0), fn(F_gsp), fn(size == 4 ? F_stf : F_std), fl();
        } else if (bt == VT_LLONG) {
            size = 8;
            r = gv(RC_INT);
            get(vtop->r2), fn(F_psh), get(r), fn(F_psh), fl();
        } else {
            size = 4;
            if (!direct(vtop))
                gv(RC_INT);
            pushval(vtop), fn(F_psh), fl();
        }
        args_size += size;
        vtop--;
    }
    call_or_jmp(0);
    if (args_size)
        num(args_size), fn(F_adj), fl();
    vtop--;
}

/* arguments start above the three words pushed by the call */
ST_FUNC void gfunc_prolog(Sym *func_sym)
{
    CType *func_type = &func_sym->type;
    int addr = B4_FRAME, align, size;
    Sym *sym = func_type->ref;

    loc = 0;
    func_vc = 0;
    func_sub_sp_offset = ind;
    fix(0, 7), fn(F_ent), fl();
    if ((func_vt.t & VT_BTYPE) == VT_STRUCT) {
        func_vc = addr;
        addr += 4;
    }
    while ((sym = sym->next) != NULL) {
        size = type_size(&sym->type, &align);
        gfunc_set_param(sym, addr, 0);
        addr += (size + 3) & ~3;
    }
}

ST_FUNC void gfunc_epilog(void)
{
    int saved_ind;

    n1(C_STA), fn(F_ssp), n1(C_RET), fl();
    saved_ind = ind;
    ind = func_sub_sp_offset;
    fix((-loc + 3) & -4, 7), fn(F_ent), fl();
    ind = saved_ind;
}

ST_FUNC void gen_fill_nops(int bytes)
{
    while (bytes--)
        n1(C_STA), n1(C_POP), fl();
}

ST_FUNC void ggoto(void)
{
    call_or_jmp(20);
    vtop--;
}

/* --------------------------------------------------------- arithmetic */

ST_FUNC void gen_opi(int op)
{
    int r, id = 0, a, b;

    switch (op) {
    case '+': break;
    case '-': break;
    case '*': break;
    case '&': id = F_and; break;
    case '|': id = F_or; break;
    case '^': id = F_xor; break;
    case TOK_SHL: id = F_shl; break;
    case TOK_SHR: id = F_shr; break;
    case TOK_SAR: id = F_sar; break;
    case '/': case TOK_PDIV: id = F_div; break;
    case '%': id = F_mod; break;
    case TOK_UDIV: id = F_udiv; break;
    case TOK_UMOD: id = F_umod; break;
    case TOK_ADDC1: id = F_addc; break;
    case TOK_ADDC2: id = F_adde; break;
    case TOK_SUBC1: id = F_subc; break;
    case TOK_SUBC2: id = F_sube; break;
    case TOK_UMULL:
        gv2(RC_INT, RC_INT);
        /* both registers are overwritten, others may still need them */
        save_reg_upstack(vtop[-1].r, 2);
        save_reg_upstack(vtop[0].r, 2);
        a = vtop[-1].r, r = b = vtop[0].r;
        if (a == b)
            vtop->r = VT_CONST, r = get_reg(RC_INT);
        get(a), get(b), fn(F_umull), put(r), put(a), fl();
        b = r;
        vtop--;
        vtop->r = a, vtop->r2 = b;
        return;
    default:
        /* comparison */
        if ((vtop->r & (VT_VALMASK | VT_LVAL | VT_SYM)) == VT_CONST) {
            b = vtop->c.i;
            vswap();
            a = gv(RC_INT);
            vswap();
            cmp_const = b;
            vtop--;
            vset_VT_CMP(op);
            vtop->cmp_r = b4_cmp_r = a | CMP_CONST;
        } else {
            gv2(RC_INT, RC_INT);
            a = vtop[-1].r, b = vtop[0].r;
            vtop--;
            vset_VT_CMP(op);
            vtop->cmp_r = b4_cmp_r = a | b << 2;
        }
        return;
    }

    if (!direct(vtop) || !direct(vtop - 1)) {
        if ((vtop->r & (VT_VALMASK | VT_LVAL)) == VT_CONST) {
            vswap(), gv(RC_INT), vswap();
        } else
            gv2(RC_INT, RC_INT);
    }
    /* the result goes to a register that is free or an operand's */
    if (reusable(vtop - 1))
        r = vtop[-1].r & VT_VALMASK;
    else if (reusable(vtop))
        r = vtop->r & VT_VALMASK;
    else
        r = get_reg(RC_INT);
    if (op == '-')
        pushval(vtop), pushval(vtop - 1), n1(C_SUB);
    else {
        pushval(vtop - 1), pushval(vtop);
        if (id)
            fn(id);
        else
            n1(op == '+' ? C_ADD : C_MUL);
    }
    put(r), fl();
    vtop--;
    vtop->r = r;
    vtop->r2 = VT_CONST;
}

ST_FUNC void gen_opf(int op)
{
    int a, b, r, id;

    if (op == TOK_NEG) {
        a = gv(RC_FLOAT);
        save_reg_upstack(a, 1);
        a -= TREG_F0;
        fn(F_gf0 + a), fn(F_fneg), fn(F_sf0 + a), fl();
        return;
    }
    gv2(RC_FLOAT, RC_FLOAT);
    a = vtop[-1].r - TREG_F0, b = vtop[0].r - TREG_F0;
    switch (op) {
    case '+': id = F_fadd; break;
    case '-': id = F_fsub; break;
    case '*': id = F_fmul; break;
    case '/': id = F_fdiv; break;
    default:
        id = F_feq + cmpfn(op >= TOK_ULT && op <= TOK_GT ? op : TOK_EQ) - F_eq;
        if (id > F_fge)
            id -= 4;    /* unsigned ones mean the same here */
        vtop--;
        vtop->r = VT_CONST;     /* the float register is free now */
        r = get_reg(RC_INT);
        fn(F_gf0 + a), fn(F_gf0 + b), fn(id), put(r), fl();
        cmp_const = 0;
        vset_VT_CMP(TOK_NE);
        vtop->cmp_r = r | CMP_CONST;
        return;
    }
    save_reg_upstack(vtop[-1].r, 2);
    fn(F_gf0 + a), fn(F_gf0 + b), fn(id);
    if ((vtop->type.t & VT_BTYPE) == VT_FLOAT)
        fn(F_frnd);
    fn(F_sf0 + a), fl();
    vtop--;
}

/* convert integers to fp 't' type */
ST_FUNC void gen_cvt_itof(int t)
{
    int r, a;
    a = gv(RC_INT);
    r = get_reg(RC_FLOAT);
    a = vtop->r;
    get(a);
    if ((vtop->type.t & VT_BTYPE) == VT_LLONG)
        get(vtop->r2), fn(F_ltof);
    else
        fn(vtop->type.t & VT_UNSIGNED ? F_utof : F_itof);
    if ((t & VT_BTYPE) == VT_FLOAT)
        fn(F_frnd);
    fn(F_sf0 + r - TREG_F0), fl();
    vtop->r = r;
    vtop->r2 = VT_CONST;
}

/* convert fp to int 't' type */
ST_FUNC void gen_cvt_ftoi(int t)
{
    int r, r2 = VT_CONST, a;
    gv(RC_FLOAT);
    r = get_reg(RC_INT);
    if ((t & VT_BTYPE) == VT_LLONG) {
        /* hold r while looking for another one */
        vpushi(0);
        vtop->r = r;
        r2 = get_reg(RC_INT);
        vtop--;
    }
    a = vtop->r;
    fn(F_gf0 + a - TREG_F0), fn(F_ftol);
    if (r2 != VT_CONST)
        put(r2);
    else
        n1(C_POP);
    put(r), fl();
    vtop->r = r;
    vtop->r2 = r2;
}

/* convert from one floating point type to another */
ST_FUNC void gen_cvt_ftof(int t)
{
    int r = gv(RC_FLOAT) - TREG_F0;
    if ((t & VT_BTYPE) == VT_FLOAT && (vtop->type.t & VT_BTYPE) != VT_FLOAT)
        save_reg_upstack(vtop->r, 1),
        fn(F_gf0 + r), fn(F_frnd), fn(F_sf0 + r), fl();
}

/* char/short to int conversion */
ST_FUNC void gen_cvt_csti(int t)
{
    int r = gv(RC_INT), sh = (t & VT_BTYPE) == VT_SHORT;
    save_reg_upstack(r, 1);
    get(r);
    if (t & VT_UNSIGNED)
        num(sh ? 65535 : 255), fn(F_and);
    else
        fn(sh ? F_xh : F_xb);
    put(r), fl();
}

ST_FUNC void gen_increment_tcov (SValue *sv)
{
    tcc_error("no test coverage on b4");
}

/* Save the stack pointer onto the stack */
ST_FUNC void gen_vla_sp_save(int addr)
{
    fn(F_gsp), localaddr(addr), fn(F_stw), fl();
}

/* Restore the SP from a location on the stack */
ST_FUNC void gen_vla_sp_restore(int addr)
{
    localaddr(addr), fn(F_ldw), fn(F_ssp), fl();
}

/* Subtract from the stack pointer, and push the resulting value onto the stack */
ST_FUNC void gen_vla_alloc(CType *type, int align)
{
    int r = gv(RC_INT);
    get(r), fn(F_gsp), n1(C_SUB), num(-8u), fn(F_and), fn(F_ssp), fl();
    vpop();
}

/* end of b4 code generator */
/*************************************************************/
#endif
/*************************************************************/
