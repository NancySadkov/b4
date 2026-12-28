/* fc1 -- fortran to C: fc1 in.f out.c

   Integer, real, double precision and logical variables, arrays up to three
   dimensions, common, data, all of the control statements, functions,
   subroutines, statement functions and formatted input and output.
   Reals are kept in double precision.  No complex, no equivalence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <setjmp.h>

enum { I = 'i', R = 'd', L = 'l', S = 's' };
struct sym {
    struct sym *next;
    char nm[8];
    int type, nd, arg, common, off, ext, func, used, sf, set;
    char *dim[3], blk[8];
};
static struct sym *syms;
static char stm[1500], *p, lab[8], fnm[8];
static FILE *in, *out, *body;
static int lineno, errs, unit_, ftype, ndata, nlab;
static jmp_buf next_;
static struct cm { struct cm *next; char nm[8]; int size; } *cms;
static struct { char lab[8]; char *var; int id; } dos[30];
static int ndo, ids;
static char data[30][400];
static char fmts[60][8];
static int nfmt;

static void err(char *s)
{
    printf("%d: %s\n", lineno, s);
    errs++;
    longjmp(next_, 1);
}
static char *dup_(char *s) { char *t = malloc(strlen(s) + 1); if (!t) exit(1); return strcpy(t, s); }
static char *cat(char *a, char *b, char *c)
{
    char *t = malloc(strlen(a) + strlen(b) + strlen(c) + 1);
    if (!t) exit(1);
    return strcat(strcat(strcpy(t, a), b), c);
}
static int intsz(int t) { return t == R ? 8 : 4; }
static char *ct(int t) { return t == R ? "double" : "int"; }

/* a statement, blanks removed except in strings; 0 at the end */
static char ahead[200];
static int have;
static int rdline(char *b)
{
    int n, i;
    for (;;) {
        if (!fgets(b, 190, in)) return 0;
        lineno++;
        b[strcspn(b, "\r\n")] = 0;
        if (*b == 'c' || *b == 'C' || *b == '*' || *b == '!') continue;
        for (i = n = 0; b[i]; i++) n |= b[i] != ' ' && b[i] != '\t';
        if (n) return 1;
    }
}
static int cont(char *b)
{
    int i;
    for (i = 0; i < 5; i++) if (b[i] != ' ') return 0;
    return b[5] && b[5] != ' ' && b[5] != '0';
}
static void squeeze(char *s, char **o)
{
    char *q = *o;
    int c, n;
    while ((c = *s)) {
        if (q > stm + 1300) err("statement too long");
        if (c == '\'') {
            *q++ = c, s++;
            while (*s) { if (*s == '\'') { if (s[1] != '\'') break; *q++ = '\1', s += 2; continue; } *q++ = *s++; }
            *q++ = '\'';
            if (*s) s++;
            continue;
        }
        if (isdigit(c) && (q == stm || !isalnum(q[-1]))) {
            char *t = s;
            for (n = 0; isdigit(*t); t++) n = n * 10 + *t - '0';
            if (tolower(*t) == 'h' && n > 0 && n < 200 && (q[-1] == ',' || q[-1] == '(' || q[-1] == '/')) {
                *q++ = '\'';
                for (t++; n--; ) { *q++ = *t == '\'' ? '\1' : *t ? *t : ' '; if (*t) t++; }
                *q++ = '\'';
                s = t;
                continue;
            }
            while (s < t) *q++ = *s++;
            continue;
        }
        if (c != ' ' && c != '\t') *q++ = tolower(c);
        s++;
    }
    *q = 0;
    *o = q;
}
static int statement(void)
{
    char b[200], *q = stm, *s;
    int i;
    if (have) strcpy(b, ahead), have = 0;
    else if (!rdline(b)) return 0;
    memset(lab, 0, sizeof lab);
    for (i = 0, s = b; *s == ' '; s++) ;
    if (s < b + 6) while (isdigit(*s) && i < 6) { if (i || *s != '0') lab[i++] = *s; s++; }
    squeeze(s, &q);
    while (rdline(ahead)) {
        if (!cont(ahead)) { have = 1; break; }
        squeeze(ahead + 6, &q);
    }
    p = stm;
    return 1;
}

/* ---- symbols */
static struct sym *look(char *nm)
{
    struct sym *s;
    for (s = syms; s; s = s->next) if (!strcmp(s->nm, nm)) return s;
    s = calloc(1, sizeof *s);
    strcpy(s->nm, nm);
    s->type = *nm >= 'i' && *nm <= 'n' ? I : R;
    s->next = syms;
    return syms = s;
}
static int getname(char *nm)
{
    int n = 0;
    if (!isalpha(*p)) return 0;
    while (isalnum(*p) || *p == '_') { if (n < 6) nm[n++] = *p; p++; }
    nm[n] = 0;
    return 1;
}
static struct sym *name(void) { char nm[8]; if (!getname(nm)) err("name expected"); return look(nm); }
static void need(int c) { if (*p != c) { static char m[] = "x expected"; m[0] = c; err(m); } p++; }
static int at(char *s) { int n = strlen(s); if (strncmp(p, s, n)) return 0; p += n; return 1; }

/* ---- expressions: the C text and the type */
struct ex { char *s; int t, lv; };
static struct ex expr(void);
static struct ex mk(char *s, int t) { struct ex e; e.s = s, e.t = t, e.lv = 0; return e; }
static char *cname(struct sym *s, int addr)
{
    char b[80];
    s->used = 1;
    if (s->common) sprintf(b, addr ? "((%s*)(c_%s+%d))" : "(*(%s*)(c_%s+%d))", ct(s->type), s->blk, s->off);
    else sprintf(b, s->nd ? "%sv_%s" : s->arg ? addr ? "%sv_%s" : "(*%sv_%s)" : addr ? "(&%sv_%s)" : "%sv_%s", "", s->nm);
    return dup_(b);
}
static struct { char *f; int n; int res; char *c; } intr[] = {
    {"abs",1,R,"f_abs"},{"iabs",1,I,"f_iabs"},{"float",1,R,"(double)"},{"dble",1,R,"(double)"},{"sngl",1,R,"(double)"},
    {"ifix",1,I,"(int)"},{"int",1,I,"(int)"},{"idint",1,I,"(int)"},{"sqrt",1,R,"sqrt"},{"dsqrt",1,R,"sqrt"},{"sin",1,R,"sin"},{"dsin",1,R,"sin"},
    {"cos",1,R,"cos"},{"dcos",1,R,"cos"},{"atan",1,R,"atan"},{"datan",1,R,"atan"},{"atan2",2,R,"atan2"},{"exp",1,R,"exp"},{"dexp",1,R,"exp"},
    {"tan",1,R,"tan"},{"tanh",1,R,"f_tanh"},{"alog",1,R,"log"},{"log",1,R,"log"},{"dlog",1,R,"log"},{"alog10",1,R,"f_log10"},
    {"mod",2,I,"f_mod"},{"amod",2,R,"f_amod"},{"sign",2,R,"f_sign"},{"isign",2,I,"f_isign"},{"dim",2,R,"f_dim"},{"idim",2,I,"f_idim"},
    {"amax1",9,R,"f_max"},{"amin1",9,R,"f_min"},{"max0",9,I,"f_imax"},{"min0",9,I,"f_imin"},{"max1",9,I,"(int)f_max"},{"min1",9,I,"(int)f_min"},
    {"amax0",9,R,"(double)f_imax"},{"amin0",9,R,"(double)f_imin"},{0}
};
static char *args(int *np)              /* actual arguments, by reference */
{
    char *r = dup_(""), b[8];
    struct ex e;
    int n = 0;
    need('(');
    if (*p != ')') for (;;) {
        char *s = p;
        int whole = 0;
        if (getname(b)) {
            struct sym *y;
            if (*p == ',' || *p == ')') {
                y = look(b);
                whole = 1;
                if (y->ext) r = cat(r, n ? "," : "", cat("(void*)f_", y->nm, "_")), y->used = 1;
                else r = cat(r, n ? "," : "", cname(y, 1));
            } else {
                y = look(b);
                p = s;
                e = expr();
                whole = 1;
                if (e.lv) r = cat(r, n ? ",&" : "&", e.s);
                else r = cat(r, n ? ",&(" : "&(", cat(ct(e.t), "){", cat(e.s, "}", "")));
            }
        }
        if (!whole) {
            p = s;
            if (*p == '\'') { e = expr(); r = cat(r, n ? "," : "", e.s); }
            else { e = expr(); r = cat(r, n ? ",&(" : "&(", cat(ct(e.t), "){", cat(e.s, "}", ""))); }
        }
        n++;
        if (*p != ',') break;
        p++;
    }
    need(')');
    if (np) *np = n;
    return r;
}
static struct ex element(struct sym *s)     /* of an array, after ( */
{
    struct ex e;
    char *r = 0, *mul = 0;
    int k = 0;
    do {
        p++;
        e = expr();
        if (e.t == R) e.s = cat("(int)(", e.s, ")");
        if (k >= s->nd) err("too many subscripts");
        r = !r ? cat("(", e.s, ")-1") : cat(r, "+", cat(mul, "*((", cat(e.s, ")-1)", "")));
        mul = k ? cat(mul, "*(", cat(s->dim[k], ")", "")) : cat("(", s->dim[k], ")");
        k++;
    } while (*p == ',');
    need(')');
    if (k != s->nd && k != 1) err("subscripts missing");
    e = mk(cat(cname(s, 1), "[", cat(r, "]", "")), s->type);
    e.lv = 1;
    return e;
}
static struct ex prim(void)
{
    struct ex e;
    char nm[8], *s = p, b[64];
    struct sym *y;
    int i, n;
    if (*p == '(') { p++; e = expr(); need(')'); e.s = cat("(", e.s, ")"); e.lv = 0; return e; }
    if (*p == '\'') {
        char *r = cat("", "\"", "");
        for (p++; *p && *p != '\''; p++) { b[0] = *p == 1 ? '\'' : *p, b[1] = 0; r = cat(r, *p == '"' || *p == '\\' ? "\\" : "", b); }
        need('\'');
        return mk(cat(r, "\"", ""), S);
    }
    if (at(".true.")) return mk("1", L);
    if (at(".false.")) return mk("0", L);
    if (isdigit(*p) || *p == '.') {
        while (isdigit(*p)) p++;
        i = 0;
        if (*p == '.' && !(isalpha(p[1]) && isalpha(p[2]))) { i = 1, p++; while (isdigit(*p)) p++; }
        if ((*p == 'e' || *p == 'd') && (isdigit(p[1]) || (p[1] == '+' || p[1] == '-') && isdigit(p[2]))) { i = 1, *p = 'e', p += 2; while (isdigit(*p)) p++; }
        if (p == s || p - s > 60) err("bad number");
        if (!i) while (*s == '0' && s + 1 < p) s++;
        memcpy(b, s, p - s), b[p - s] = 0;
        return mk(dup_(b), i ? R : I);
    }
    if (!getname(nm)) err("bad expression");
    y = look(nm);
    if (*p != '(') { e = mk(cname(y, 0), y->type); e.lv = 1; return e; }
    if (y->nd) return element(y);
    if (y->sf) {                        /* statement function */
        p++;
        s = cat("sf_", y->nm, "(");
        for (n = 0; ; n++) { e = expr(); s = cat(s, n ? "," : "", e.s); if (*p != ',') break; p++; }
        need(')');
        return mk(cat(s, ")", ""), y->type);
    }
    if (!y->ext && !y->arg) for (i = 0; intr[i].f; i++) if (!strcmp(intr[i].f, nm)) {
        char *r = dup_("");
        p++;
        for (n = 0; ; n++) {
            e = expr();
            if (intr[i].n == 9) e.s = cat(intr[i].c[strlen(intr[i].c) - 4] == 'i' ? "(int)(" : "(double)(", e.s, ")");
            r = cat(r, n ? "," : "", e.s);
            if (*p != ',') break;
            p++;
        }
        need(')');
        n++;
        if (intr[i].n == 9 ? n < 2 : n != intr[i].n) err("argument count");
        if (intr[i].n == 9) { sprintf(b, "(%d,", n); return mk(cat(intr[i].c, b, cat(r, ")", "")), intr[i].res); }
        return mk(cat("(", intr[i].c, cat("(", r, "))")), intr[i].res);
    }
    y->func = 1, y->used = 1;
    s = args(0);
    if (y->arg) return mk(cat(cat("((", ct(y->type), "(*)())v_"), y->nm, cat(")(", s, ")")), y->type);
    return mk(cat("f_", y->nm, cat("_(", s, ")")), y->type);
}
static struct ex power(void)
{
    struct ex a = prim(), b;
    if (p[0] == '*' && p[1] == '*') {
        p += 2;
        if (*p == '-') { p++; b = power(); b.s = cat("-(", b.s, ")"); } else b = power();
        if (b.t == I) return mk(cat(a.t == I ? "f_ipow(" : "f_dpow(", a.s, cat(",", b.s, ")")), a.t);
        return mk(cat("pow(", a.s, cat(",", b.s, ")")), R);
    }
    return a;
}
static struct ex two(struct ex a, char *op, struct ex b)
{
    if (a.t == S || b.t == S) err("string in expression");
    return mk(cat(a.s, op, b.s), a.t == R || b.t == R ? R : I);
}
static struct ex term(void)
{
    struct ex a = power(), b;
    while (*p == '*' && p[1] != '*' || *p == '/') {
        int c = *p++;
        b = power();
        if (c == '/' && a.t != R && b.t != R) a = mk(cat("f_idiv(", a.s, cat(",", b.s, ")")), I);
        else a = two(a, c == '*' ? "*" : "/", b);
    }
    return a;
}
static struct ex arith(void)
{
    struct ex a, b;
    if (*p == '-') { p++; a = term(); a = mk(cat("-(", a.s, ")"), a.t); }
    else { if (*p == '+') p++; a = term(); }
    while (*p == '+' || *p == '-') { int c = *p++; b = term(); a = two(a, c == '+' ? "+" : "-", b); if (c == '-') a.s = cat("(", a.s, ")"); }
    return a;
}
static struct ex rel(void)
{
    struct ex a = arith(), b;
    char *o = at(".lt.") ? "<" : at(".le.") ? "<=" : at(".eq.") ? "==" : at(".ne.") ? "!=" : at(".gt.") ? ">" : at(".ge.") ? ">=" : 0;
    if (!o) return a;
    b = arith();
    a = two(a, o, b);
    return mk(cat("(", a.s, ")"), L);
}
static struct ex not(void) { struct ex e; if (at(".not.")) { e = not(); return mk(cat("!(", e.s, ")"), L); } return rel(); }
static struct ex and(void) { struct ex a = not(), b; while (at(".and.")) b = not(), a = mk(cat(a.s, "&&", b.s), L); return a; }
static struct ex expr(void) { struct ex a = and(), b; while (at(".or.")) b = and(), a = mk(cat(cat("(", a.s, ")||("), b.s, ")"), L); return a; }

/* ---- statements */
static char *label(void)
{
    char b[12];
    int n = 0;
    while (isdigit(*p) && n < 6) { if (n || *p != '0') b[n++] = *p; p++; }
    b[n] = 0;
    if (!n) err("label expected");
    return dup_(b);
}
static int spec(struct sym *s, int type)    /* dimensions in a declaration */
{
    if (type) s->type = type, s->set = 1;
    if (*p == '(') {
        s->nd = 0;
        do {
            struct ex e;
            p++;
            if (s->nd == 3) err("too many dimensions");
            e = expr();
            s->dim[s->nd++] = e.s;
        } while (*p == ',');
        need(')');
    }
    return 0;
}
static int size(struct sym *s)
{
    int n = intsz(s->type), i;
    for (i = 0; i < s->nd; i++) n *= atoi(s->dim[i]);
    return n;
}
struct cv { struct cv *next; struct sym *s; };
static struct cv *cvs, **cvl = &cvs;

/* all is declared: give the variables their places in the common blocks */
static void place(void)
{
    struct cv *c;
    struct cm *m;
    for (c = cvs; c; c = c->next) {
        int *n = 0;
        static struct cm *at_[20];
        static int off[20], cnt;
        int i;
        if (c == cvs) cnt = 0;
        for (m = cms; m && strcmp(m->nm, c->s->blk); m = m->next) ;
        if (!m) {
            m = calloc(1, sizeof *m), strcpy(m->nm, c->s->blk), m->next = cms, cms = m;
            fprintf(out, "extern char c_%s[];\n", m->nm);
        }
        for (i = 0; i < cnt && at_[i] != m; i++) ;
        if (i == cnt) { if (cnt == 20) err("too many commons"); at_[cnt] = m, off[cnt++] = 0; }
        n = &off[i];
        c->s->off = *n, *n += size(c->s);
        if (*n > m->size) m->size = *n;
    }
    cvs = 0;
}

static void iolist(char *fn, int rd)
{
    struct ex e;
    char *s, nm[8];
    while (*p) {
        if (*p == ',') p++;
        if (*p == '(') {                /* implied do? find v=a,b at this level */
            char *q = p, *eq = 0, *cm = 0, *end;
            int d = 0;
            for (; *q; q++) {
                if (*q == '\'') { while (*++q && *q != '\'') ; if (!*q) break; continue; }
                if (*q == '(') d++;
                else if (*q == ')') { if (!--d) break; }
                else if (d == 1 && *q == ',' && !eq) cm = q;
                else if (d == 1 && *q == '=') eq = q;
            }
            if (eq && cm && *q) {
                struct sym *v;
                struct ex a, b, c;
                end = q;
                s = p + 1;
                *cm = 0, *end = 0;
                p = cm + 1;
                v = name(); need('=');
                a = expr(); need(','); b = expr();
                c = *p == ',' ? (p++, expr()) : mk("1", I);
                fprintf(body, "for(%s=%s;%s<=%s;%s+=%s){", cname(v, 0), a.s, cname(v, 0), b.s, cname(v, 0), c.s);
                p = s;
                iolist(fn, rd);
                fprintf(body, "}\n");
                p = end + 1;
                continue;
            }
        }
        s = p;
        if (getname(nm) && (!*p || *p == ',') && look(nm)->nd) {    /* a whole array */
            struct sym *y = look(nm);
            int i;
            char *n = "1";
            for (i = 0; i < y->nd; i++) n = cat(n, "*", cat("(", y->dim[i], ")"));
            fprintf(body, "{int i_;for(i_=0;i_<%s;i_++)%s%c(%s%s[i_]);}\n", n, fn, y->type, rd ? "&" : "", cname(y, 1));
            continue;
        }
        p = s;
        e = expr();
        if (rd && !e.lv) err("cannot read into this");
        fprintf(body, "%s%c(%s%s);\n", fn, e.t, rd ? "&" : "", e.s);
        if (*p && *p != ',') err("bad list");
    }
}

static void io(int rd)
{
    char *u = rd ? "5" : "6", *f = 0, *endl_ = 0, *errl = 0;
    if (*p == '(') {
        p++;
        if (*p == '*') p++; else u = expr().s;
        if (*p == ',') {
            p++;
            if (*p == '*') p++, f = "*";
            else if (isdigit(*p)) f = label();
            else if (at("end=")) endl_ = label();
        }
        while (*p == ',') { p++; if (at("end=")) endl_ = label(); else if (at("err=")) errl = label(); else err("bad control list"); }
        need(')');
        if (!f) f = "*";
    } else {                            /* print 10,list */
        if (*p == '*') p++, f = "*"; else f = label();
        if (*p) need(',');
    }
    fprintf(body, "f_io(%d,%s,%s%s);\n", rd, u, *f == '*' ? "0" : "fmt_", *f == '*' ? "" : f);
    iolist(rd ? "f_r" : "f_w", rd);
    if (endl_) fprintf(body, "if(f_end())goto L%s;\n", endl_);
    else fprintf(body, rd ? "f_end1();\n" : "f_end();\n");
    (void)errl;
}

static void dostart(char *l)
{
    struct sym *v = name();
    struct ex a, b, c;
    char *t;
    need('=');
    a = expr(); need(','); b = expr();
    c = *p == ',' ? (p++, expr()) : mk("1", I);
    if (*p) err("bad do");
    if (ndo == 30) err("do nesting");
    t = cname(v, 0);
    ids++;
    /* as then: the body is done at least once */
    fprintf(body, "%s=%s;{%s e_%d=%s,s_%d=%s;D%d:;\n", t, a.s, ct(v->type), ids, b.s, ids, c.s, ids);
    strcpy(dos[ndo].lab, l), dos[ndo].var = t, dos[ndo++].id = ids;
}

static void stmt(int inif);
static void format(void)
{
    char *q;
    if (!*lab) err("format without label");
    if (nfmt < 60) strcpy(fmts[nfmt++], lab);
    fprintf(out, "static char fmt_%s_%d[]=\"", lab, unit_);
    for (q = p; *q; q++) { if (*q == '"' || *q == '\\') putc('\\', out); if (*q == 1) fprintf(out, "\\001"); else putc(*q, out); }
    fprintf(out, "\";\n");
}

static void dodata(void)
{
    /* data a,b/1,2/,c/3*0/ */
    struct sym *v[30];
    struct ex e;
    int n, i, k, rep, idx;
    char b[500];
    for (;;) {
        for (n = 0; ; ) { if (n == 30) err("data"); v[n++] = name(); if (*p == '(') err("data: whole arrays only"); if (*p != ',') break; p++; }
        need('/');
        i = idx = 0, rep = 0;
        for (;;) {
            int neg = 0;
            if (*p == '-') neg = 1, p++;
            e = prim();
            rep = 1;
            if (*p == '*') { rep = atoi(e.s); p++; if (*p == '-') neg = 1, p++; e = prim(); }
            while (rep--) {
                if (i == n) err("too many data");
                k = v[i]->nd ? size(v[i]) / intsz(v[i]->type) : 1;
                sprintf(b, "%s[%d]=%s%s;", cname(v[i], 1), idx, neg ? "-" : "", e.s);
                if (ndata == 0) data[0][0] = 0, ndata = 1;
                if (strlen(data[ndata - 1]) + strlen(b) > 390) { if (ndata == 30) err("too much data"); data[ndata++][0] = 0; }
                strcat(data[ndata - 1], b);
                if (++idx == k) idx = 0, i++;
            }
            if (*p != ',') break;
            p++;
        }
        need('/');
        if (!*p) return;
        if (*p == ',') p++;
    }
}

static int decl(void)
{
    int t = 0;
    char *s = p, nm[8];
    struct sym *y;
    if (at("integer")) t = I;
    else if (at("doubleprecision")) t = R;
    else if (at("real")) t = R;
    else if (at("logical")) t = L;
    if (t || at("dimension")) {
        if (*p == '=' || *p == '(') { p = s; return 0; }
        if (*p == '*') { p++; while (isdigit(*p)) p++; }
        for (;;) { spec(name(), t); if (*p != ',') break; p++; }
    } else if (at("common")) {
        strcpy(nm, "blank");
        for (;;) {
            struct cv *c;
            if (*p == '/') { p++; strcpy(nm, "blank"); if (*p != '/') getname(nm); need('/'); }
            y = name(), spec(y, 0);
            c = calloc(1, sizeof *c), c->s = y, strcpy(y->blk, nm);
            y->common = 1;
            *cvl = c, cvl = &c->next;
            if (*p == ',') p++;
            if (!*p) break;
        }
    } else if (at("external")) for (;;) { y = name(), y->ext = 1; if (*p != ',') break; p++; }
    else if (at("equivalence")) err("equivalence is not done");
    else if (at("complex")) err("complex is not done");
    else return 0;
    if (*p) err("bad declaration");
    return 1;
}

static void assign(void)
{
    struct sym *s = name();
    struct ex l, r;
    if (*p == '(' && !s->nd) {
        /* a statement function */
        char *a = dup_(""), nm[8];
        struct sym *old[8], cp[8];
        int n = 0, i;
        p++;
        for (;;) {
            if (!getname(nm) || n == 8) err("not an array");
            old[n] = look(nm), cp[n] = *old[n];
            old[n]->arg = old[n]->common = old[n]->nd = 0;
            a = cat(a, n ? "," : "", cat(ct(old[n]->type), " v_", nm));
            n++;
            if (*p != ',') break;
            p++;
        }
        need(')');
        if (*p != '=') err("not an array");
        p++;
        r = expr();
        fprintf(out, "static %s sf_%s_%d(%s){return %s;}\n#define sf_%s sf_%s_%d\n", ct(s->type), s->nm, unit_, a, r.s, s->nm, s->nm, unit_);
        s->sf = 1;
        for (i = 0; i < n; i++) { struct sym *nx = old[i]->next; int us = cp[i].used; *old[i] = cp[i]; old[i]->next = nx; old[i]->used = us; }
        return;
    }
    if (*p == '(') l = element(s); else l = mk(cname(s, 0), s->type);
    need('=');
    r = expr();
    if (*p) err("bad statement");
    fprintf(body, "%s=%s;\n", l.s, r.s);
}

/* is it an assignment: = outside of ( ) and no , after it */
static int isassign(void)
{
    char *q = p;
    int d = 0, eq = 0;
    if (!isalpha(*q)) return 0;
    while (isalnum(*q)) q++;
    if (*q != '=' && *q != '(') return 0;
    if (*q == '(') { for (; *q; q++) { if (*q == '\'') return 0; if (*q == '(') d++; if (*q == ')' && !--d) break; } if (!*q || q[1] != '=') return 0; q++; }
    for (; *q; q++) {
        if (*q == '\'') return eq;
        if (*q == '(') d++; else if (*q == ')') d--;
        else if (!d && *q == '=') eq = 1;
        else if (!d && *q == ',') return 0;
    }
    return eq;
}

static void stmt(int inif)
{
    struct ex e;
    char *a, *b, *c;
    int i;
    if (isassign()) { assign(); return; }
    if (at("continue")) { fprintf(body, ";\n"); return; }
    if (at("goto")) {
        if (*p == '(') {
            c = "";
            i = 0;
            do { p++; a = label(); { char n[12]; sprintf(n, "%d", ++i); c = cat(c, "case ", cat(n, ":goto L", cat(a, ";", ""))); } } while (*p == ',');
            need(')');
            if (*p == ',') p++;
            e = expr();
            fprintf(body, "switch(%s){%s}\n", e.s, c);
        } else if (isdigit(*p)) fprintf(body, "goto L%s;\n", label());
        else {                          /* assigned */
            struct sym *v = name();
            if (*p == ',') p++;
            need('(');
            fprintf(body, "switch(%s){", cname(v, 0));
            for (;;) { a = label(); fprintf(body, "case %s:goto L%s;", a, a); if (*p != ',') break; p++; }
            need(')');
            fprintf(body, "}\n");
        }
    } else if (at("if(")) {
        e = expr();
        need(')');
        if (isdigit(*p)) {
            a = label(); need(','); b = label(); need(','); c = label();
            fprintf(body, "{%s t_=%s;if(t_<0)goto L%s;if(t_==0)goto L%s;goto L%s;}\n", ct(e.t), e.s, a, b, c);
        } else {
            if (inif) err("if in if");
            fprintf(body, "if(%s){", e.s);
            stmt(1);
            fprintf(body, "}\n");
            return;
        }
    } else if (at("do")) { a = label(); if (*p == ',') p++; if (inif) err("do in if"); dostart(a); return; }
    else if (at("call")) {
        struct sym *s = name();
        if (s->arg) fprintf(body, "((int(*)())v_%s)(%s);\n", s->nm, *p == '(' ? args(0) : "");
        else fprintf(body, "f_%s_(%s);\n", s->nm, *p == '(' ? args(0) : "");
    } else if (at("return")) fprintf(body, "goto Lret;\n");
    else if (at("stop")) { fprintf(body, "f_stop(\"%s\");\n", p); return; }
    else if (at("pause")) { fprintf(body, "f_pause(\"%s\");\n", p); return; }
    else if (at("callexit")) fprintf(body, "f_stop(\"\");\n");
    else if (at("read")) { io(1); return; }
    else if (at("write")) { io(0); return; }
    else if (at("print")) { io(0); return; }
    else if (at("rewind")) fprintf(body, "f_rew(%s);\n", expr().s);
    else if (at("endfile")) fprintf(body, "f_eof(%s);\n", expr().s);
    else if (at("backspace")) fprintf(body, "f_bsp(%s);\n", expr().s);
    else if (at("assign")) { a = label(); need('t'); need('o'); fprintf(body, "%s=%s;\n", cname(name(), 0), a); }
    else err("unknown statement");
    if (*p) err("bad statement");
}

static void begin(void)                 /* start of a program unit */
{
    syms = 0, cvs = 0, cvl = &cvs, ndo = ndata = nfmt = 0, ftype = 0, *fnm = 0;
    unit_++;
}

static void copybody(void)
{
    int c;
    rewind(body);
    while ((c = getc(body)) >= 0) putc(c, out);
}

static void unit(void)                  /* translate one; stm holds its first */
{
    struct sym *s;
    char *al = "", *decls;
    int kind = 0, i, first = 1, more = 1, ended = 0;
    static struct sym *an[40];
    int na = 0;

    begin();
    if (!(body = fopen("f.tmp2", "w"))) { printf("cannot make f.tmp2\n"); exit(1); }
    for (; more; more = statement(), first = 0) {
        int lb = 0;
        if (setjmp(next_)) continue;
        if (!strcmp(p, "end")) { if (*lab) fprintf(body, "L%s:;\n", lab); ended = 1; break; }
        if (at("format")) { format(); continue; }
        if (first) {
            char *sv = p;
            if (at("subroutine")) kind = 1;
            else if (at("blockdata")) { kind = 1, strcpy(fnm, "blkdat"); continue; }
            else if (at("program")) { continue; }
            else {
                char *q = strstr(p, "function");
                int t = !q ? -1 : q == p ? 0 : !strncmp(p, "integer", 7) && q == p + 7 ? I : !strncmp(p, "real", 4) && q == p + 4 ? R
                    : !strncmp(p, "logical", 7) && q == p + 7 ? L : !strncmp(p, "doubleprecision", 15) && q == p + 15 ? R : -1;
                if (t >= 0) kind = 2, ftype = t, p = q + 8;
            }
            if (kind) {
                s = name(), strcpy(fnm, s->nm);
                if (ftype) s->type = ftype;
                if (*p == '(') { do { p++; if (*p == ')') break; if (na == 40) err("arguments"); an[na] = name(), an[na++]->arg = 1; } while (*p == ','); need(')'); }
                continue;
            }
            p = sv;
        }
        if (!isassign() && decl()) continue;
        if (at("data") && !isassign()) { if (cvs) place(); dodata(); continue; }
        if (cvs) place();
        if (*lab) { fprintf(body, "L%s:;\n", lab); lb = 1; }
        fprintf(body, "\n");
        stmt(0);
        if (lb) while (ndo && !strcmp(dos[ndo - 1].lab, lab)) {
            ndo--;
            i = dos[ndo].id;
            fprintf(body, "%s+=s_%d;if(s_%d<0?%s>=e_%d:%s<=e_%d)goto D%d;}\n", dos[ndo].var, i, i, dos[ndo].var, i, dos[ndo].var, i, i);
        }
    }
    if (ndo) printf("%d: do without end %s\n", lineno, dos[0].lab), errs++;
    if (!ended && !more) printf("%d: end is missing\n", lineno), errs++;
    fclose(body);
    if (!(body = fopen("f.tmp2", "r"))) exit(1);

    /* the heading */
    for (i = 0; i < na; i++) al = cat(al, i ? "," : "", cat(ct(an[i]->type), " *v_", an[i]->nm));
    for (s = syms; s; s = s->next)
        if (s->func || s->ext && !s->arg) fprintf(out, "%s f_%s_();\n", ct(s->type), s->nm);
    if (!kind) fprintf(out, "int main(){\n");
    else fprintf(out, "%s f_%s_(%s){\n", kind == 2 ? ct(look(fnm)->type) : "int", fnm, al);
    for (s = syms; s; s = s->next) {
        if (s->arg || s->common || s->func || s->ext || s->sf) continue;
        if (kind == 1 && !strcmp(s->nm, fnm)) continue;
        if (!s->used && !s->nd && !(kind == 2 && !strcmp(s->nm, fnm))) continue;
        decls = "";
        if (s->nd) { char n[20]; sprintf(n, "[%d]", size(s) / intsz(s->type)); decls = dup_(n); }
        fprintf(out, "static %s v_%s%s;\n", ct(s->type), s->nm, decls);
    }
    for (i = 0; i < nfmt; i++) fprintf(out, "#define fmt_%s fmt_%s_%d\n", fmts[i], fmts[i], unit_);
    if (ndata) {
        fprintf(out, "static int d_;if(!d_){d_=1;\n");
        for (i = 0; i < ndata; i++) fprintf(out, "%s\n", data[i]);
        fprintf(out, "}\n");
    }
    copybody();
    fclose(body);
    if (!kind) fprintf(out, "Lret:f_stop(\"\");return 0;}\n");
    else if (kind == 2) fprintf(out, "Lret:return v_%s;}\n", fnm);
    else fprintf(out, "Lret:return 0;}\n");
    for (i = 0; i < nfmt; i++) fprintf(out, "#undef fmt_%s\n", fmts[i]);
    for (s = syms; s; s = s->next) if (s->sf) fprintf(out, "#undef sf_%s\n", s->nm);
}

int main(int argc, char **argv)
{
    if (argc != 3 || !(in = fopen(argv[1], "r"))) { printf("cannot open %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    if (!(out = fopen(argv[2], "w"))) { printf("cannot create %s\n", argv[2]); return 1; }
    fprintf(out, "#include <f77.h>\n");
    while (statement()) unit();
    for (; cms; cms = cms->next) fprintf(out, "char c_%s[%d];\n", cms->nm, cms->size);
    fclose(out);
    remove("f.tmp2");
    return errs != 0;
}
