/* flib -- the fortran library: functions and formatted input and output */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <ctype.h>
#include "f77.h"

double f_abs(double x) { return x < 0 ? -x : x; }
int f_iabs(int x) { return x < 0 ? -x : x; }
double f_tanh(double x) { double a, b; if (x > 20) return 1; if (x < -20) return -1; a = exp(x), b = exp(-x); return (a - b) / (a + b); }
double f_log10(double x) { return log(x) / 2.302585092994045684; }
double f_amod(double a, double b) { double q = a / b; q = q < 0 ? -floor(-q) : floor(q); return a - q * b; }
int f_mod(int a, int b) { return a % b; }
int f_idiv(int a, int b) { return a / b; }
double f_sign(double a, double b) { a = f_abs(a); return b < 0 ? -a : a; }
int f_isign(int a, int b) { a = f_iabs(a); return b < 0 ? -a : a; }
double f_dim(double a, double b) { return a > b ? a - b : 0; }
int f_idim(int a, int b) { return a > b ? a - b : 0; }
double f_dpow(double x, int n) { double r = 1; int m = n < 0; if (m) n = -n; for (; n; n >>= 1, x *= x) if (n & 1) r *= x; return m ? 1 / r : r; }
int f_ipow(int x, int n) { int r = 1; if (n < 0) return x == 1 ? 1 : x == -1 ? n & 1 ? -1 : 1 : 0; for (; n; n >>= 1, x *= x) if (n & 1) r *= x; return r; }
#define MM(nm, t, op) t nm(int n, ...) { va_list a; t r, x; va_start(a, n); r = va_arg(a, t); while (--n) if ((x = va_arg(a, t)) op r) r = x; va_end(a); return r; }
MM(f_max, double, >) MM(f_min, double, <) MM(f_imax, int, >) MM(f_imin, int, <)

static FILE *unit[100];
static char wr[100];
static char rec[1024];                  /* the record */
static int pos, len, rd, eof, free_, u_;
static char *fmt, *fp, *back;           /* format, where in it, where to repeat */
static struct { char *at; int n; } st[10];
static int sp, rep;                     /* open groups; what is left of 3i5 */
static char *repat;
static int used;                        /* a value was taken since `back' */

static void err(char *s) { fflush(stdout); fprintf(stderr, "fortran: %s, unit %d\n", s, u_); exit(1); }
static FILE *file(int u, int w)
{
    char n[12];
    if (u < 0 || u > 99) err("bad unit");
    if (u == 5 && !unit[5]) return stdin;
    if (u == 6 && !unit[6]) return stdout;
    if (unit[u] && wr[u] != w) fclose(unit[u]), unit[u] = 0;
    if (!unit[u]) {
        sprintf(n, "fort%02d", u);
        if (!(unit[u] = fopen(n, w ? "w" : "r"))) err("cannot open");
        wr[u] = w;
    }
    return unit[u];
}
static void record(void)                /* begin the next */
{
    if (rd) {
        if (eof) return;
        if (u_ == 5) fflush(stdout);
        if (!fgets(rec, sizeof rec, file(u_, 0))) eof = 1, rec[0] = 0;
        len = strcspn(rec, "\n"), rec[len] = 0;
    } else len = 0;
    pos = 0;
}
static void endrec(void)
{
    if (rd) return;
    rec[len] = 0;
    fprintf(file(u_, 1), "%s\n", rec);
    if (ferror(file(u_, 1))) err("write error");
}
static void out(char *s, int n)
{
    while (n--) { if (pos > 1000) err("record too long"); while (len < pos) rec[len++] = ' '; rec[pos++] = *s++; if (pos > len) len = pos; }
}
void f_io(int r, int u, char *f)
{
    rd = r, u_ = u, eof = 0;
    fmt = f, free_ = !f;
    sp = rep = used = 0;
    if (f) { if (*f != '(') err("bad format"); fp = back = f + 1; }
    record();
}
static int num(void) { int n = 0; while (isdigit(*fp)) n = n * 10 + *fp++ - '0'; return n; }

/* go on in the format up to an item for data; its letter, w and d.
   0: the end was reached and no data is wanted */
static int item(int want, int *w, int *d)
{
    int n, c, guard = 0;
    static int rc, rw, rd_;
    if (rep) { rep--; *w = rw, *d = rd_; used = 1; return rc; }
    for (;;) {
        c = *fp;
        if (!c || ++guard > 10000) err("bad format");
        if (c == ',') { fp++; continue; }
        if (c == '/') { fp++; endrec(); record(); continue; }
        if (c == ')') {
            if (sp) {
                if (--st[sp - 1].n > 0) fp = st[sp - 1].at; else sp--, fp++;
                continue;
            }
            if (!want) return 0;
            if (!used && back != fmt + 1) back = fmt + 1;
            else if (!used) err("format without items");
            endrec(), record();
            fp = back, used = 0;
            continue;
        }
        if (c == '\'') {
            for (fp++; *fp && *fp != '\''; fp++) { char q = *fp == 1 ? '\'' : *fp; if (rd) pos++; else out(&q, 1); }
            if (*fp) fp++;
            continue;
        }
        if (c == '-' || c == '+') { fp++; n = num(); if (*fp == 'p') fp++; continue; }
        {
            char *s0 = fp;
            n = isdigit(c) ? num() : 1;
            c = *fp++;
            if (c == '(') {
                if (sp == 9) err("bad format");
                if (!sp) back = s0;
                if (n < 1) n = 1;
                st[sp].at = fp, st[sp++].n = n;
                continue;
            }
        }
        if (c == 'x') { pos += n; if (!rd) while (len < pos && len < 1000) rec[len++] = ' '; continue; }
        if (c == 't') { pos = num() - 1; if (pos < 0) pos = 0; continue; }
        if (c == 'p') continue;
        if (!strchr("iefgdal", c)) err("bad format");
        if (!want) return 0;
        rw = num(), rd_ = 0;
        if (*fp == '.') fp++, rd_ = num();
        rc = c, rep = n - 1;
        *w = rw, *d = rd_, used = 1;
        return c;
    }
}
static void field(char *s, int w)       /* right adjusted; stars if too long */
{
    int n = strlen(s);
    if (!w) { out(s, n); return; }
    if (n > w) { while (w--) out("*", 1); return; }
    while (w-- > n) out(" ", 1);
    out(s, n);
}
static void real(double x, int c, int w, int d)
{
    char b[400], *e;
    int ex = 0;
    if (c == 'i') { sprintf(b, "%.0f", x); field(b, w); return; }
    if (c == 'g') c = x != 0 && (f_abs(x) < 0.1 || f_abs(x) >= f_dpow(10., d)) ? 'e' : 'f';
    if (c == 'f') {
        sprintf(b, "%.*f", d, x);
        if (w && strlen(b) > w && (e = strstr(b, "0.")) && (e == b || e[-1] == '-')) memmove(e, e + 1, strlen(e));
        field(b, w);
        return;
    }
    if (d < 1) d = 1;
    sprintf(b, "%.*e", d - 1, x);       /* d.ddde+xx to 0.ddddE+xx */
    if ((e = strchr(b, 'e'))) {
        char m[400];
        int i, n = 0, neg = b[0] == '-';
        ex = x == 0 ? 0 : atoi(e + 1) + 1;
        *e = 0;
        for (i = neg; b[i]; i++) if (b[i] != '.') m[n++] = b[i];
        m[n] = 0;
        sprintf(b, "%s0.%s%c%c%02d", neg ? "-" : "", m, 'e', ex < 0 ? '-' : '+', ex < 0 ? -ex : ex);
    }
    field(b, w);
}
void f_wi(int x)
{
    int w, d, c;
    char b[20];
    if (free_) { sprintf(b, " %d", x); out(b, strlen(b)); return; }
    c = item(1, &w, &d);
    if (c == 'a') { memcpy(b, &x, 4), b[4] = 0; field(b, w); return; }
    if (c != 'i' && c != 'l') { real(x, c, w, d); return; }
    sprintf(b, "%d", x);
    field(b, w);
}
void f_wd(double x)
{
    int w, d, c;
    char b[40];
    if (free_) { sprintf(b, " %.7g", x); out(b, strlen(b)); return; }
    c = item(1, &w, &d);
    if (c == 'a') { memcpy(b, &x, 8), b[8] = 0; field(b, w); return; }
    real(x, c, w, d);
}
void f_wl(int x)
{
    int w, d;
    if (free_) { out(x ? " t" : " f", 2); return; }
    item(1, &w, &d);
    field(x ? "t" : "f", w);
}
void f_ws(char *s)
{
    int w, d, n = strlen(s);
    if (free_) { out(" ", 1); out(s, n); return; }
    item(1, &w, &d);
    if (w && n > w) out(s, w); else field(s, w);
}
static char *take(char *b, int w)       /* the characters of a field */
{
    int i;
    if (free_) {
        while (!eof) {
            while (rec[pos] == ' ' || rec[pos] == ',' || rec[pos] == '\t') pos++;
            if (pos < len) break;
            record();
        }
        for (i = 0; rec[pos] && !strchr(" ,\t", rec[pos]); pos++) if (i < 99) b[i++] = rec[pos];
        b[i] = 0;
        return b;
    }
    if (!w) w = len > pos ? len - pos : 0;
    for (i = 0; w--; pos++) if (i < 99) b[i++] = pos < len ? rec[pos] : ' ';
    b[i] = 0;
    return b;
}
static double val(int w, int d)
{
    char b[100], t[110], *s = take(b, w);
    int i, n = 0, dot = 0;
    for (i = 0; s[i]; i++) if (s[i] != ' ') { t[n] = s[i] == 'd' || s[i] == 'D' ? 'e' : s[i]; if (t[n++] == '.') dot = 1; }
    t[n] = 0;
    if (!n) return 0;
    {
        char *e;
        double x = strtod(t, &e);
        if (*e) err("bad number");
        if (!dot && d) x /= f_dpow(10., d);
        return x;
    }
}
void f_ri(int *x)
{
    int w = 0, d = 0, c = free_ ? 'i' : item(1, &w, &d);
    char b[100];
    if (c == 'a') { memset(x, ' ', 4); take(b, w ? w : 4); memcpy(x, b, strlen(b) < 4 ? strlen(b) : 4); return; }
    { double v = val(w, 0); if (!eof) *x = v; }
}
void f_rd(double *x)
{
    int w = 0, d = 0, c = free_ ? 'f' : item(1, &w, &d);
    char b[100];
    if (c == 'a') { memset(x, ' ', 8); take(b, w ? w : 8); memcpy(x, b, strlen(b) < 8 ? strlen(b) : 8); return; }
    { double v = val(w, d); if (!eof) *x = v; }
}
void f_rl(int *x)
{
    int w = 0, d = 0;
    char b[100], *s;
    if (!free_) item(1, &w, &d);
    for (s = take(b, w); *s == ' ' || *s == '.'; s++) ;
    *x = *s == 't' || *s == 'T';
}
int f_end(void)
{
    int w, d;
    if (!free_) rep = 0, item(0, &w, &d);
    endrec();
    return eof;
}
void f_end1(void) { if (f_end()) err("end of file"); }
void f_stop(char *s)
{
    int i;
    fflush(stdout);
    if (*s) fprintf(stderr, "stop %s\n", s);
    for (i = 0; i < 100; i++) if (unit[i]) fclose(unit[i]);
    exit(0);
}
void f_pause(char *s) { int c; fflush(stdout); fprintf(stderr, "pause %s\n", s); while ((c = getchar()) >= 0 && c != '\n') ; }
void f_rew(int u) { if (u >= 0 && u < 100 && unit[u]) fclose(unit[u]), unit[u] = 0; }
void f_eof(int u) { f_rew(u); }
void f_bsp(int u) { u_ = u; err("no backspace"); }
