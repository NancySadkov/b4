/* db -- debug: db [core [namelist]], without names core and a.out;
   if the first file is a program the program itself is looked at.
   Addresses and values are hexadecimal; an expression is made of numbers,
   symbols, . (the last address), + and -.
     e/ word    e\ byte    e' character   e" string    e? instruction
     e: as symbol+offset   e= hex, octal, decimal      e! put into the last word
     newline next    ^ previous    $ registers, who called    % quit   */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include "b4isa.h"
#include "cmd.h"
#include "dis.h"

static unsigned char *co, *ao;
static int clen, alen, prog, wfd = -1, half;
static struct obj ob;
static struct b4_trap *t;
static unsigned stk, stke, brk_, dot, dot2;
static char *cname = "core";
#define BASE B4_CORE

static int off(unsigned a)              /* place of an address in the file, or -1 */
{
    unsigned o;
    if (prog) { o = a - BASE + 32; return a >= BASE && o < 32 + ob.text + ob.data && o < clen ? o : -1; }
    if (a >= stk && a < stke) o = 512 + a - stk;
    else if (a >= BASE && a < brk_) o = 512 + (stke - stk) + a - BASE;
    else return -1;
    return o < clen ? o : -1;
}
static int byte(unsigned a) { int o = off(a); return o < 0 ? -1 : co[o]; }
static int nib(unsigned a) { int b = byte(a >> 1); return b < 0 ? -1 : a & 1 ? b >> 4 : b & 15; }
static int word(unsigned a, unsigned *v)
{
    int i, b;
    for (*v = i = 0; i < 4; i++) { if ((b = byte(a + i)) < 0) return 0; *v |= b << 8 * i; }
    return 1;
}
static void sym(unsigned v)
{
    int i, k = -1;
    for (i = 0; i < ob.nsym; i++)
        if (ob.sym[i].type != 'A' && ob.sym[i].value <= v && (k < 0 || ob.sym[i].value > ob.sym[k].value)) k = i;
    if (k < 0 || v < BASE || v >= BASE + ob.text + ob.data + ob.bss) { printf("%x", v); return; }
    printf("%s", ob.sym[k].name);
    if (v != ob.sym[k].value) printf("+%x", v - ob.sym[k].value);
}
static char *p;
static int expr(unsigned *r)            /* 1 if there was one, -1 if bad */
{
    unsigned v = 0, x;
    int any = 0, neg = 0, i, n;
    char nm[17];
    for (;;) {
        while (*p == ' ') p++;
        if (*p == '+') { if (!any) v = dot; p++, any = 1; continue; }
        if (*p == '-') { if (!any) v = dot; p++, neg = 1, any = 1; continue; }
        if (*p == '.') p++, x = dot;
        else if (isalnum(*p) || *p == '_') {
            char *s = p, *e;
            for (n = 0; isalnum(*p) || *p == '_'; p++) if (n < 16) nm[n++] = *p;
            nm[n] = 0;
            for (i = 0; i < ob.nsym && strcmp(ob.sym[i].name, nm); i++) ;
            if (i < ob.nsym) x = ob.sym[i].value;
            else { x = strtoul(s, &e, 16); if (e != p) return -1; }
        } else break;
        v += neg ? -x : x, neg = 0, any = 1;
    }
    *r = v;
    return any;
}
static void show(int c)
{
    unsigned v, x;
    int b, k;
    char s[32];
    sym(dot), printf(half && c == '?' ? "'" : ""), printf("%c\t", c);
    switch (c) {
    case '/': if (!word(dot, &v)) goto bad; printf("%x\n", v); dot2 = dot + 4; return;
    case '\\': if ((b = byte(dot)) < 0) goto bad; printf("%x\n", b); dot2 = dot + 1; return;
    case '\'': if ((b = byte(dot)) < 0) goto bad;
        if (b >= ' ' && b < 0177) printf("%c\n", b); else printf("\\%03o\n", b);
        dot2 = dot + 1; return;
    case '"': if (byte(dot) < 0) goto bad;
        for (dot2 = dot; (b = byte(dot2)) > 0 && dot2 - dot < 500; dot2++) if (b >= ' ' && b < 0177) putchar(b); else printf("\\%03o", b);
        dot2++; printf("\n"); return;
    case '?':
        if (byte(dot) < 0) goto bad;
        v = 2 * dot + half;
        for (k = 0; k < 8; k++) {
            int f;
            v = dis(v, nib, s, &x, &f);
            if (f == 2 && x >= BASE) sym(x), printf(" . ");
            else if (f == 1 && x >= BASE && x < BASE + ob.text + ob.data + ob.bss) sym(x), printf(" ");
            else printf("%s ", s);
            if (s[0] == '@' || nib(v) < 0) break;
        }
        printf("\n");
        dot2 = v / 2, half = v & 1;
        return;
    }
bad:
    printf("?\n");
    dot2 = dot;
}
static void regs(void)
{
    static char *why[] = { "quit", "bad system call", "memory fault", "illegal instruction", "stack", "division by zero" };
    unsigned a, r, n;
    if (prog) { printf("?\n"); return; }
    printf("%s\npc\t", t->cause <= 5 ? why[t->cause] : "?");
    sym(t->ip / 2);
    printf("%s\nsp\t%x\na\t%x\ne\t%x\n", t->ip & 1 ? "'" : "", t->sp, t->a, t->e);
    for (n = 0; n < 4; n++) printf("r%d\t%x\n", n, t->r[n]);
    printf("from");
    for (a = t->a, n = 0; n < 20 && a && word(a, &r); n++) { printf(" "); sym(r / 2); if (!word(a + 4, &a)) break; }
    printf("\n");
}
int main(int argc, char **argv)
{
    static char ln[256];
    unsigned v;
    int c, last = '/', any;
    char *nl = "a.out";
    if (argc > 1) cname = argv[1];
    if (argc > 2) nl = argv[2];
    if (!(co = readfile(cname, &clen))) { printf("%s not found\n", cname); return 1; }
    if (clen >= 32 && *(unsigned *)co == 0407) {
        prog = 1;
        if (readobj(co, clen, &ob)) { printf("Bad format: %s\n", cname); return 1; }
        dot = BASE;
    } else {
        t = (struct b4_trap *)co;
        if (clen < 512) { printf("%s: not a core\n", cname); return 1; }
        brk_ = t->arg, stk = t->sp & -512;
        stke = stk + clen - 512 - (brk_ - BASE);
        if (brk_ < BASE || stke < stk || stke - stk > 66000) stke = stk;
        if ((ao = readfile(nl, &alen))) readobj(ao, alen, &ob);
        else printf("no namelist\n");
        dot = t->ip / 2;
    }
    dot2 = dot;
    for (;;) {
        fflush(stdout);
        if (!fgets(ln, sizeof ln, stdin)) return 0;
        ln[strcspn(ln, "\n")] = 0;
        p = ln;
        if ((any = expr(&v)) < 0) { printf("?\n"); continue; }
        if (any && *p != '!' && *p != '=' && *p != ':') dot = v, half = 0;
        c = *p;
        switch (c) {
        case 0: if (!any) dot = dot2; show(last); break;
        case '^': dot = last == '/' ? dot - 4 : dot - 1, half = 0; show(last); break;
        case '/': case '\\': case '\'': case '"': case '?': last = c; show(c); break;
        case ':': sym(any ? v : dot), printf("\n"); break;
        case '=': if (!any) v = dot; printf("%x %o %d\n", v, v, v); break;
        case '$': regs(); break;
        case '%': case 'q': return 0;
        case '!':
            if (!any || (c = off(dot)) < 0 || off(dot + 3) < 0) { printf("?\n"); break; }
            if (wfd < 0 && (wfd = open(cname, 2)) < 0) { printf("cannot write %s\n", cname); break; }
            memcpy(co + c, &v, 4);
            lseek(wfd, c, 0), write(wfd, &v, 4);
            break;
        default: printf("?\n");
        }
    }
}
