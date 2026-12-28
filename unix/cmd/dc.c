/* dc -- desk calculator, reverse polish, any precision */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"

/* value: digits base 10000, low first, times 10 to the -scale; or a string */
typedef struct { int refs, neg, scale, n; char *str; int d[1]; } V;
#define B 10000
static V *st[1000], *reg[256][50];
static int sp, rp[256], scale, ibase = 10, obase = 10;
static jmp_buf top;
static int level;

static void err(char *s) { printf("%s\n", s); longjmp(top, 1); }
static V *new(int n)
{
    V *v = calloc(1, sizeof *v + n * sizeof(int));
    if (!v) err("out of space");
    v->refs = 1, v->n = n;
    return v;
}
static void drop(V *v) { if (v && !--v->refs) free(v->str), free(v); }
static V *hold(V *v) { v->refs++; return v; }
static V *norm(V *v) { while (v->n && !v->d[v->n - 1]) v->n--; if (!v->n) v->neg = 0; return v; }
static void push(V *v) { if (sp == 1000) { drop(v); err("stack overflow"); } st[sp++] = v; }
static V *pop(void) { if (!sp) err("empty stack"); return st[--sp]; }
static V *popn(void) { V *v = pop(); if (v->str) { drop(v); err("nonnumeric argument"); } return v; }
static V *small(int x)
{
    V *v = new(3);
    if (x < 0) v->neg = 1, x = -x;
    v->d[0] = x % B, v->d[1] = x / B % B, v->d[2] = x / B / B;
    return norm(v);
}
static int cmpm(V *a, V *b)
{
    int i;
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    for (i = a->n - 1; i >= 0; i--) if (a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1;
    return 0;
}
static V *muls(V *a, int m)             /* by a small number; new */
{
    V *r = new(a->n + 2);
    int i, c = 0;
    for (i = 0; i < a->n; i++) c += a->d[i] * m, r->d[i] = c % B, c /= B;
    r->d[i++] = c % B, r->d[i] = c / B;
    r->neg = a->neg, r->scale = a->scale;
    return norm(r);
}
static V *shift(V *a, int k)            /* digits by 10^k, k may be < 0; new */
{
    V *r;
    int q, i, p, c;
    if (k >= 0) {
        q = k / 4;
        for (p = 1, i = k % 4; i--; ) p *= 10;
        r = new(a->n + q + 1);
        for (c = 0, i = 0; i < a->n; i++) c += a->d[i] * p, r->d[i + q] = c % B, c /= B;
        r->d[i + q] = c;
    } else {
        k = -k, q = k / 4;
        for (p = 1, i = k % 4; i--; ) p *= 10;
        if (q >= a->n) return new(0);
        r = new(a->n - q);
        for (c = 0, i = a->n - 1; i >= q; i--) c = c * B + a->d[i], r->d[i - q] = c / p, c %= p;
    }
    r->neg = a->neg;
    return norm(r);
}
static V *rescale(V *a, int s)          /* eats a */
{
    V *r;
    if (a->scale == s) return a;
    r = shift(a, s - a->scale);
    r->scale = s;
    drop(a);
    return r;
}
static V *addv(V *a, V *b, int sub)     /* eats both */
{
    int s = a->scale > b->scale ? a->scale : b->scale, i, c, n, bn;
    V *r, *x, *y;
    a = rescale(a, s), b = rescale(b, s);
    bn = b->neg ^ sub;
    if (a->neg == bn) {
        n = a->n > b->n ? a->n : b->n;
        r = new(n + 1);
        for (c = i = 0; i <= n; i++) {
            c += (i < a->n ? a->d[i] : 0) + (i < b->n ? b->d[i] : 0);
            r->d[i] = c % B, c /= B;
        }
        r->neg = a->neg;
    } else {
        x = a, y = b, n = a->neg;
        if (cmpm(a, b) < 0) x = b, y = a, n = bn;
        r = new(x->n);
        for (c = i = 0; i < x->n; i++) {
            c = x->d[i] - (i < y->n ? y->d[i] : 0) - c;
            r->d[i] = c < 0 ? c + B : c, c = c < 0;
        }
        r->neg = n;
    }
    r->scale = s;
    drop(a), drop(b);
    return norm(r);
}
static V *mulv(V *a, V *b, int s)       /* eats both; to scale s if less */
{
    V *r = new(a->n + b->n + 1);
    int i, j, c;
    for (i = 0; i < a->n; i++) {
        for (c = j = 0; j < b->n; j++) c += a->d[i] * b->d[j] + r->d[i + j], r->d[i + j] = c % B, c /= B;
        for (; c; j++) c += r->d[i + j], r->d[i + j] = c % B, c /= B;
    }
    r->neg = a->neg ^ b->neg, r->scale = a->scale + b->scale;
    drop(a), drop(b);
    norm(r);
    return r->scale > s ? rescale(r, s) : r;
}
static V *divi(V *a, V *b, V **rem)     /* of the digits; keeps both */
{
    V *q = new(a->n + 1), *r, *t;
    int i, j, lo, hi, m;
    if (!b->n) { drop(q); err("divide by zero"); }
    r = new(b->n + 2);
    r->n = 0;
    for (i = a->n - 1; i >= 0; i--) {
        for (j = r->n; j > 0; j--) r->d[j] = r->d[j - 1];
        r->d[0] = a->d[i], r->n++;
        norm(r);
        if (cmpm(r, b) < 0) continue;
        {   /* guess from the leading digits */
            double x = 0, y = 0;
            for (j = 0; j < 4; j++) {
                x = x * B + (r->n - 1 - j >= 0 ? r->d[r->n - 1 - j] : 0);
                y = y * B + (b->n - 1 - j >= 0 ? b->d[b->n - 1 - j] : 0);
            }
            if (r->n > b->n) x *= B;
            m = x / y;
            if (m > B - 1) m = B - 1;
        }
        lo = m, hi = 0;
        for (;;) {
            t = muls(b, lo);
            t->neg = 0;
            if (cmpm(t, r) <= 0) break;
            drop(t), lo--;
        }
        for (j = 0; j < r->n; j++) {
            int c = r->d[j] - (j < t->n ? t->d[j] : 0) - hi;
            r->d[j] = c < 0 ? c + B : c, hi = c < 0;
        }
        norm(r);
        drop(t);
        while (cmpm(r, b) >= 0) {
            for (hi = j = 0; j < r->n; j++) {
                int c = r->d[j] - (j < b->n ? b->d[j] : 0) - hi;
                r->d[j] = c < 0 ? c + B : c, hi = c < 0;
            }
            norm(r), lo++;
        }
        q->d[i] = lo;
    }
    if (rem) *rem = r; else drop(r);
    return norm(q);
}
static V *divv(V *a, V *b, int mod)     /* eats both; b is not 0 */
{
    V *q, *r, *x;
    int an = a->neg, bn = b->neg, s;
    if (!b->n) { drop(a), drop(b); err("divide by zero"); }
    if (mod) {
        s = scale + b->scale;
        if (s < a->scale) s = a->scale;
        x = rescale(hold(a), s);
        r = divv(hold(a), hold(b), 0);
        drop(a);
        q = mulv(r, b, 1 << 30);
        return addv(x, q, 1);
    }
    x = shift(a, scale + b->scale - a->scale);
    x->neg = 0;
    q = divi(x, b, 0);
    q->neg = an ^ bn, q->scale = scale;
    drop(x), drop(a), drop(b);
    return norm(q);
}
static int toint(V *v)                  /* eats it */
{
    int i, x = 0;
    v = rescale(v, 0);
    for (i = v->n - 1; i >= 0; i--) { if (x > 200000) { drop(v); err("number too large"); } x = x * B + v->d[i]; }
    if (v->neg) x = -x;
    drop(v);
    return x;
}
static V *sqrtv(V *a)
{
    V *x, *y, *t;
    int s = scale > a->scale ? scale : a->scale;
    if (a->neg) { drop(a); err("sqrt of negative number"); }
    if (!a->n) return a;
    t = shift(a, 2 * s - a->scale);
    drop(a);
    x = new(t->n / 2 + 2);
    x->d[x->n - 1] = 1;                 /* larger than the root */
    for (;;) {
        y = divi(t, x, 0);
        y->scale = 0;
        y = addv(y, hold(x), 0);
        {
            V *two = small(2), *z = divi(y, two, 0);
            drop(two), drop(y), y = z;
        }
        if (cmpm(y, x) >= 0) break;
        drop(x), x = y;
    }
    drop(y), drop(t);
    x->scale = s;
    return x;
}
static int col;
static void out(int c)
{
    if (col == 69) printf("\\\n"), col = 0;
    putchar(c), col++;
}
static void outdig(int x, int b)
{
    char t[12];
    int n = 0, w = 0, k;
    if (b <= 16) { out("0123456789ABCDEF"[x]); return; }
    for (k = b - 1; k; k /= 10) w++;
    out(' ');
    for (; n < w; x /= 10) t[n++] = '0' + x % 10;
    while (n) out(t[--n]);
}
static void print(V *v)
{
    col = 0;
    if (v->str) { fputs(v->str, stdout); return; }
    if (v->neg) out('-');
    if (obase == 10) {
        V *t = v;
        int i, n;
        char b[5], *s = malloc(v->n * 4 + 8 + v->scale), *p = s;
        if (!s) err("out of space");
        for (i = 0; i < t->n; i++) {
            sprintf(b, "%04d", t->d[i]);
            *p++ = b[3], *p++ = b[2], *p++ = b[1], *p++ = b[0];
        }
        n = p - s;
        while (n && s[n - 1] == '0') n--;
        while (n < v->scale) s[n++] = '0';
        for (i = n - 1; i >= 0; i--) { if (i == v->scale - 1) out('.'); out(s[i]); }
        if (!n) out('0');
        free(s);
    } else {
        V *t = shift(v, -v->scale), *b = small(obase < 0 ? -obase : obase), *f, *r;
        int n = 0, m = 64, *d = malloc(m * sizeof *d), i, k;
        t->neg = 0;
        f = hold(v);
        do {
            V *q = divi(t, b, &r);
            if (n == m) d = realloc(d, (m *= 2) * sizeof *d);
            if (!d) err("out of space");
            r->scale = 0;
            d[n++] = toint(r);
            drop(t), t = q;
        } while (t->n);
        while (n) outdig(d[--n], obase);
        free(d), drop(t);
        if (v->scale) {
            /* the fraction: as many digits as hold it */
            V *p10, *x = shift(f, 0), *one = small(1);
            x->neg = 0;
            p10 = shift(one, v->scale);
            drop(one);
            divi(x, p10, &r), drop(x);
            out('.');
            one = small(1);
            for (i = 0; cmpm(one, p10) < 0 && i < 1000; i++) {
                V *y = muls(r, obase), *q, *o;
                y->neg = 0;
                q = divi(y, p10, &r);
                k = toint(q);
                outdig(k, obase);
                drop(y);
                o = muls(one, obase), drop(one), one = o;
            }
            drop(one), drop(p10);
        }
        drop(b), drop(f);
    }
}

static char *in[100];
static FILE *inf;
static int next(void) { if (level) return *in[level] ? *in[level]++ & 0377 : -1; return getc(inf); }
static void back(int c) { if (c < 0) return; if (level) in[level]--; else ungetc(c, inf); }

static V *number(int c)
{
    V *v = small(0), *t;
    int dot = 0, neg = 0, frac = 0, d;
    if (c == '_') neg = 1, c = next();
    for (;; c = next()) {
        if (c == '.' && !dot) { dot = 1; continue; }
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        t = muls(v, dot ? 10 : ibase), drop(v);
        v = addv(t, small(d), 0);
        frac += dot;
    }
    back(c);
    v->scale = frac;
    if (v->n) v->neg = neg;
    return v;
}

static void run(void);
static void exec_(V *v)
{
    int l = level;
    if (!v->str) { push(v); return; }
    if (level == 99) { drop(v); err("nesting depth"); }
    in[++level] = v->str;
    run();
    if (level > l) level = l;
    drop(v);
}
static int quitn;

static void cond(int c, int not)
{
    V *a, *b;
    int r, x = next() & 0377;
    if (sp < 2) err("empty stack");
    a = popn(), b = popn();
    b = addv(a, b, 1);                  /* top minus second */
    r = !b->n ? 0 : b->neg ? -1 : 1;
    drop(b);
    r = c == '=' ? r == 0 : c == '<' ? r < 0 : r > 0;
    if (r != not) {
        if (!rp[x]) err("empty register");
        exec_(hold(reg[x][rp[x] - 1]));
    }
}

static void run(void)
{
    int c, x, n, lv = level;
    V *a, *b;
    while (!quitn && (c = next()) >= 0) {
        switch (c) {
        case ' ': case '\n': case '\t': case 0: break;
        case '+': case '-': case '*': case '/': case '%':
            if (sp < 2) err("empty stack");
            b = popn(), a = popn();
            if (c == '+' || c == '-') push(addv(a, b, c == '-'));
            else if (c == '*') {
                n = scale > a->scale ? scale : a->scale;
                if (n < b->scale) n = b->scale;
                push(mulv(a, b, n));
            } else if (!b->n) { push(a), push(b); err("divide by zero"); }
            else push(divv(a, b, c == '%'));
            break;
        case '^': {
            V *r;
            int neg = 0, s;
            if (sp < 2) err("empty stack");
            b = popn(), a = popn();
            n = toint(b);
            if (n < 0) neg = 1, n = -n;
            s = a->scale * n;
            if (s > scale && s > a->scale) s = scale > a->scale ? scale : a->scale;
            r = small(1);
            for (; n; n >>= 1) {
                if (n & 1) r = mulv(r, hold(a), 1 << 30);
                if (n > 1) a = mulv(a, hold(a), 1 << 30);
            }
            drop(a);
            if (neg) { if (!r->n) { drop(r); err("divide by zero"); } r = divv(small(1), r, 0); }
            else if (r->scale > s) r = rescale(r, s);
            push(r);
            break;
        }
        case 'v': push(sqrtv(popn())); break;
        case 's': case 'S':
            x = next() & 0377;
            a = pop();
            if (c == 's') { if (rp[x]) drop(reg[x][--rp[x]]); }
            else if (rp[x] == 50) { drop(a); err("register stack overflow"); }
            reg[x][rp[x]++] = a;
            break;
        case 'l':
            x = next() & 0377;
            push(rp[x] ? hold(reg[x][rp[x] - 1]) : small(0));
            break;
        case 'L':
            x = next() & 0377;
            if (!rp[x]) err("empty register");
            push(reg[x][--rp[x]]);
            break;
        case 'd': a = pop(); push(a); push(hold(a)); break;
        case 'p': if (!sp) err("empty stack"); print(st[sp - 1]); putchar('\n'); break;
        case 'P': a = pop(); print(a); drop(a); break;
        case 'f': for (n = sp - 1; n >= 0; n--) print(st[n]), putchar('\n'); break;
        case 'c': while (sp) drop(st[--sp]); break;
        case 'q': if (level < 2) exit(0); quitn = 2; break;
        case 'Q': n = toint(popn()); if (n > level) exit(0); quitn = n; break;
        case 'x': exec_(pop()); break;
        case 'X': push(small((a = popn())->scale)); drop(a); break;
        case 'Z': a = pop();
            if (a->str) n = strlen(a->str);
            else for (n = 4 * a->n; n > 1 && (x = n - 1, 1); n--) { int p = 1, k = x % 4; while (k--) p *= 10; if (a->d[x / 4] / p % 10) break; }
            drop(a), push(small(n)); break;
        case 'z': push(small(sp)); break;
        case 'k': n = toint(popn()); if (n < 0 || n > 1000) err("bad scale"); scale = n; break;
        case 'K': push(small(scale)); break;
        case 'i': n = toint(popn()); if (n < 2 || n > 16) err("bad input base"); ibase = n; break;
        case 'I': push(small(ibase)); break;
        case 'o': n = toint(popn()); if (n < 2 || n > 9999) err("bad output base"); obase = n; break;
        case 'O': push(small(obase)); break;
        case '[': {
            int d = 1, m = 32;
            a = new(0);
            a->str = malloc(m);
            for (n = 0; a->str && (c = next()) >= 0; a->str[n++] = c) {
                if (c == '[') d++;
                if (c == ']' && !--d) break;
                if (n + 2 > m) a->str = realloc(a->str, m *= 2);
            }
            if (!a->str) err("out of space");
            a->str[n] = 0;
            push(a);
            break;
        }
        case '<': case '>': case '=': cond(c, 0); break;
        case '?': {
            char b1[512];
            fflush(stdout);
            if (!fgets(b1, sizeof b1, stdin)) break;
            a = new(0);
            if (!(a->str = malloc(strlen(b1) + 1))) err("out of space");
            strcpy(a->str, b1);
            exec_(a);
            break;
        }
        case '!':
            n = next();
            if (n == '<' || n == '>' || n == '=') { cond(n, 1); break; }
            {
                char b1[256], *av[4];
                int f;
                static char nm[] = "/tmp/dcshx";
                for (x = 0; n >= 0 && n != '\n'; n = next()) if (x < 250) b1[x++] = n;
                b1[x++] = '\n';
                fflush(stdout);
                if ((f = creat(nm, 017)) < 0) err("cannot");
                write(f, b1, x), close(f);
                av[0] = "sh", av[1] = nm, av[2] = 0;
                call("/bin/sh", av);
                unlink(nm);
                printf("!\n");
            }
            break;
        case '#': while ((c = next()) >= 0 && c != '\n') ; break;
        default:
            if (c >= '0' && c <= '9' || c == '.' || c == '_' || c >= 'A' && c <= 'F') push(number(c));
            else printf("%c is unimplemented\n", c);
        }
        if (!level) fflush(stdout);
    }
    if (quitn && lv) quitn--;
}

static void onintr() { intr(onintr); level = 0; quitn = 0; printf("interrupt\n"); longjmp(top, 1); }

int main(int argc, char **argv)
{
    inf = stdin;
    if (argc > 1 && !(inf = fopen(argv[1], "r"))) { printf("input file ?\n"); return 1; }
    for (;;) {
        if (setjmp(top)) {
            fflush(stdout);
            level = 0, quitn = 0;
        }
        intr(onintr);
        run();
        quitn = 0;
        if (inf == stdin) break;
        inf = stdin;
    }
    return 0;
}
