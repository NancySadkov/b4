/* bas -- basic: bas [file]
   lines without a number are done at once, the others are kept */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <setjmp.h>
#include <unistd.h>
#include "cmd.h"

struct line { struct line *next; int no; char *s; };
struct var { struct var *next; char nm[8]; int ix[4], n; double v; };
struct frame { struct line *cur; char *p; double *arg; int narg; };

static struct line *prog, *cur;
static struct var *vars;
static struct frame *fr;
static char *p, in[512], file[64];
static jmp_buf top;
static int depth, returned, ended;
static double retval;
static FILE *inf;

static void err(char *s)
{
    if (cur) printf("%d: ", cur->no);
    printf("%s\n", s);
    longjmp(top, 1);
}
static void onintr() { intr(onintr); printf("\n"); if (cur) printf("%d: ", cur->no); printf("ready\n"); longjmp(top, 1); }
static int sk(void) { while (*p == ' ' || *p == '\t') p++; return *p; }
static int is(char *w)
{
    int n = strlen(w);
    sk();
    if (strncmp(p, w, n) || isalnum(p[n])) return 0;
    p += n;
    return 1;
}
static double expr(void);
static void need(int c) { if (sk() != c) err("syntax"); p++; }

static struct var *find(char *nm, int *ix, int n)
{
    struct var *v;
    for (v = vars; v; v = v->next)
        if (!strcmp(v->nm, nm) && v->n == n && !memcmp(v->ix, ix, n * sizeof *ix)) return v;
    if (!(v = calloc(1, sizeof *v))) err("out of space");
    strcpy(v->nm, nm), v->n = n, memcpy(v->ix, ix, n * sizeof *ix);
    v->next = vars;
    return vars = v;
}
static struct var *name(void)
{
    char nm[8];
    int n = 0, ix[4], k = 0;
    sk();
    if (!isalpha(*p)) err("syntax");
    while (isalnum(*p)) { if (n < 4) nm[n++] = *p; p++; }
    nm[n] = 0;
    if (*p == '[') {
        do { p++; if (k == 4) err("subscripts"); ix[k++] = expr(); } while (sk() == ',');
        need(']');
    }
    return find(nm, ix, k);
}

static struct line *lookup(int n)
{
    struct line *l;
    for (l = prog; l; l = l->next) if (l->no == n) return l;
    err("missing line");
    return 0;
}
static void run(struct line *, int);

static double call_(int no)             /* a function is a line number */
{
    struct frame f, *o = fr;
    struct line *oc = cur;
    char *op;
    double a[10];
    int n = 0;
    if (sk() != ')') for (;;) { if (n == 10) err("arguments"); a[n++] = expr(); if (sk() != ',') break; p++; }
    need(')');
    if (depth > 200) err("too many calls");
    op = p;
    f.arg = a, f.narg = n, fr = &f;
    depth++;
    retval = 0;
    run(lookup(no), 1);
    depth--;
    fr = o, cur = oc, p = op, returned = 0;
    return retval;
}

static double prim(void)
{
    static char *fn[] = { "arg", "exp", "log", "sin", "cos", "atn", "rnd", "expr", "int", "abs", "sqr", 0 };
    double x;
    char *e;
    int i, n;
    sk();
    if (isdigit(*p) || *p == '.') {
        x = strtod(p, &e);
        if (e == p) err("syntax");
        p = e;
        if (*p == '(') { p++; return call_((int)x); }
        return x;
    }
    if (*p == '(') { p++; x = expr(); need(')'); return x; }
    if (*p == '-') { p++; return -prim(); }
    if (isalpha(*p)) {
        for (n = 0; isalnum(p[n]); n++) ;
        if (p[n] == '(') {
            for (i = 0; fn[i]; i++) if (n == strlen(fn[i]) && !strncmp(p, fn[i], n)) break;
            if (!fn[i]) {               /* a variable that holds a line number */
                x = name()->v;
                p++;
                return call_((int)x);
            }
            p += n + 1;
            if (i == 6 && sk() == ')') { p++; return rand() / 32768.; }
            if (i == 7) {
                char b[512], *op;
                if (sk() != ')') expr();
                need(')');
                fflush(stdout);
                if (!fgets(b, sizeof b, stdin)) err("end of input");
                op = p, p = b, x = expr(), p = op;
                return x;
            }
            x = expr();
            need(')');
            switch (i) {
            case 0: if (!fr || x < 1 || x > fr->narg) err("argument"); return fr->arg[(int)x - 1];
            case 1: return exp(x);
            case 2: if (x <= 0) err("log"); return log(x);
            case 3: return sin(x);
            case 4: return cos(x);
            case 5: return atan(x);
            case 6: return rand() / 32768.;
            case 8: return floor(x);
            case 9: return fabs(x);
            case 10: if (x < 0) err("sqr"); return sqrt(x);
            }
        }
        return name()->v;
    }
    err("syntax");
    return 0;
}
static double pw(void) { double x = prim(); if (sk() == '^') { p++; x = pow(x, pw()); } return x; }
static double term(void)
{
    double x = pw(), y;
    for (;;) {
        if (sk() == '*') p++, x *= pw();
        else if (*p == '/') { p++, y = pw(); if (y == 0) err("divide check"); x /= y; }
        else return x;
    }
}
static double sum(void)
{
    double x = term();
    for (;;) if (sk() == '+') p++, x += term(); else if (*p == '-') p++, x -= term(); else return x;
}
static double rel(void)
{
    double x = sum(), y;
    for (;;) {
        sk();
        if (p[0] == '<' && p[1] == '=') p += 2, y = sum(), x = x <= y;
        else if (p[0] == '<' && p[1] == '>') p += 2, y = sum(), x = x != y;
        else if (p[0] == '>' && p[1] == '=') p += 2, y = sum(), x = x >= y;
        else if (p[0] == '=' && p[1] == '=') p += 2, y = sum(), x = x == y;
        else if (p[0] == '<') p++, y = sum(), x = x < y;
        else if (p[0] == '>') p++, y = sum(), x = x > y;
        else return x;
    }
}
static double expr(void)
{
    double x, y;
    char *s;
    /* an assignment is an expression */
    if (isalpha(sk())) {
        s = p;
        while (isalnum(*p)) p++;
        if (*p != '(') {
            struct var *v;
            p = s, v = name();
            if (sk() == '=' && p[1] != '=') { p++; x = expr(); return v->v = x; }
        }
        p = s;
    }
    x = rel();
    for (;;) {
        if (sk() == '&') p++, y = rel(), x = x != 0 && y != 0;
        else if (*p == '|') p++, y = rel(), x = x != 0 || y != 0;
        else return x;
    }
}

static void num(double x) { if (x == floor(x) && fabs(x) < 1e9) printf(" %.0f", x); else printf(" %g", x); }

static void list(FILE *f, int a, int b)
{
    struct line *l;
    for (l = prog; l; l = l->next) if (l->no >= a && l->no <= b) fprintf(f, "%d %s\n", l->no, l->s);
}

/* skip from the line after l to the word that closes: next, fi or else */
static struct line *block(struct line *l, char *open, char *close, char *alt)
{
    int n = 0;
    char *o = p;
    for (l = l ? l->next : 0; l; l = l->next) {
        p = l->s;
        if (is(close)) { if (!n--) { p = o; return l; } }
        else if (alt && !n && is(alt)) { p = o; return l; }
        else if (is(open)) {
            if (!strcmp(open, "if")) { expr(); if (sk()) continue; }
            else { name(); need('='); expr(); expr(); if (sk()) continue; }
            n++;
        }
    }
    p = o;
    err("unclosed block");
    return 0;
}

static void stmt(void);
static struct line *go;                 /* where to go on, if set */
static int jumped;

static void stmt(void)
{
    double x, y;
    struct var *v;
    char *s;
    struct line *l;
    int c;

    if (!sk()) return;
    if (is("print")) {
        while ((c = sk())) {
            if (c == '"') {
                for (p++; *p && *p != '"'; p++) putchar(*p);
                if (*p) p++;
            } else if (c == ',' || c == ';') p++;
            else num(expr());
        }
        putchar('\n');
        return;
    }
    if (is("for")) {                    /* for v = e e statement, or up to next */
        v = name(); need('=');
        x = expr(), y = expr();
        if (sk()) {
            s = p;
            for (; x <= y; x += 1) { v->v = x; p = s; stmt(); if (returned || jumped || ended) return; x = v->v; }
            p = s + strlen(s);
            return;
        }
        if (!cur) err("for needs a line number");
        l = block(cur, "for", "next", 0);
        v->v = x;
        while (v->v <= y) {
            struct line *c1 = cur;
            for (cur = c1->next; cur != l; ) {
                p = cur->s, jumped = 0;
                stmt();
                if (returned || ended) return;
                if (!jumped) { cur = cur->next; continue; }
                for (s = 0, cur = c1->next; cur && cur != l; cur = cur->next) if (cur == go) break;
                if (cur == go && cur != l) { jumped = 0; continue; }
                if (go == l) { jumped = 0; cur = l; break; }
                cur = c1;
                return;                 /* out of the loop */
            }
            cur = c1;
            v->v += 1;
        }
        go = l->next, jumped = 1;
        if (!go) ended = 1;
        return;
    }
    if (is("if")) {
        x = expr();
        if (sk()) { if (x != 0) stmt(); else p += strlen(p); return; }
        if (!cur) err("if needs a line number");
        if (x != 0) return;
        l = block(cur, "if", "fi", "else");
        go = l->next, jumped = 1;
        if (!go) ended = 1;
        return;
    }
    if (is("else")) {
        if (!cur) err("syntax");
        l = block(cur, "if", "fi", 0);
        go = l->next, jumped = 1;
        if (!go) ended = 1;
        return;
    }
    if (is("fi")) return;
    if (is("next")) err("next without for");
    if (is("goto")) { x = expr(); go = lookup((int)x), jumped = 1; return; }
    if (is("return")) { retval = sk() ? expr() : 0; returned = 1; return; }
    if (is("done")) {
        if (cur || depth) { ended = 1; return; }
        exit(0);
    }
    if (is("list")) {
        int a = 0, b = 1 << 30;
        if (sk()) a = b = expr();
        if (sk()) b = expr();
        list(stdout, a, b);
        return;
    }
    if (is("run")) { if (cur) err("run"); while (vars) v = vars->next, free(vars), vars = v; run(prog, 0); return; }
    if (is("save")) {
        FILE *f;
        sk();
        if (*p) strncpy(file, p, 63), p += strlen(p);
        if (!*file || !(f = fopen(file, "w"))) err("cannot save");
        list(f, 0, 1 << 30);
        fclose(f);
        return;
    }
    s = p;
    x = expr();
    if (sk()) err("syntax");
    /* the value is typed unless it was an assignment */
    while (isalnum(*s)) s++;
    if (*s == '[') { for (c = 0; *s && (c += *s == '[', c -= *s == ']', c); s++) ; if (*s) s++; }
    while (*s == ' ') s++;
    if (!(*s == '=' && s[1] != '=')) num(x), putchar('\n');
}

static void run(struct line *l, int fn)
{
    cur = l;
    returned = ended = 0;
    while (cur) {
        p = cur->s, jumped = 0;
        stmt();
        if (returned || ended) break;
        if (jumped) cur = go, jumped = 0;
        else if (sk()) err("syntax");
        else cur = cur->next;
    }
    if (!fn) cur = 0, returned = ended = 0;
}

static void store(int no, char *s)
{
    struct line **l, *n;
    for (l = &prog; *l && (*l)->no < no; l = &(*l)->next) ;
    if (*l && (*l)->no == no) n = *l, *l = n->next, free(n->s), free(n);
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) return;
    if (!(n = malloc(sizeof *n)) || !(n->s = malloc(strlen(s) + 1))) err("out of space");
    strcpy(n->s, s), n->no = no, n->next = *l, *l = n;
}

int main(int argc, char **argv)
{
    int n;
    if (argc > 1) {
        strncpy(file, argv[1], 63);
        if (!(inf = fopen(argv[1], "r"))) { printf("cannot open %s\n", argv[1]); return 1; }
    }
    for (;;) {
        setjmp(top);
        intr(onintr);
        cur = 0, fr = 0, depth = returned = ended = jumped = 0;
        fflush(stdout);
        if (inf && !fgets(in, sizeof in, inf)) fclose(inf), inf = 0;
        if (!inf && !fgets(in, sizeof in, stdin)) return 0;
        in[strcspn(in, "\n")] = 0;
        p = in;
        sk();
        if (isdigit(*p)) {
            char *s = p, *e;
            n = strtol(p, &e, 10);
            while (*e == ' ') e++;
            /* 2+3 is an expression, 10 x=2 a line */
            if (!*e || isalpha(*e)) { store(n, e); continue; }
            p = s;
        }
        stmt();
    }
}
