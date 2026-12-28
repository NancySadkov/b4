/* ed -- the editor: a c d e f g i k l m n p q r s t v w = ! */
#include <string.h>
#include <stdlib.h>
#include <setjmp.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"

#define LB 4096
static char **line;                     /* line[1..dol] */
static int nline, dol, dot, a1, a2, given;
static char fname[65], lb[LB], pat[512], rhs[512], *lp, globp_[1024];
static char *globp;                     /* commands of g */
static int *mark_;                      /* lines g has to visit */
static int marks[26];
static jmp_buf top;
static char *loc1, *loc2, *braces[10], *bracee[10];

static void err(void) { say("?\n"); globp = 0; longjmp(top, 1); }

static void onintr()
{
    intr(onintr);
    say("\n?\n");
    globp = 0;
    lseek(0, 0, 2);
    longjmp(top, 1);
}

static char ib[512];
static int ic, in;
static int peekc = -1;
static int gch(void)
{
    int c;
    if (peekc >= 0) { c = peekc; peekc = -1; return c; }
    if (globp) {
        if (*globp) return *globp++;
        return -1;
    }
    if (ic == in) {
        ic = 0;
        in = read(0, ib, sizeof ib);
        if (in <= 0) { in = 0; return -1; }
    }
    return ib[ic++] & 0177;
}

static char *keep(char *s, int n)
{
    char *p = malloc(n + 1);
    if (!p) err();
    memcpy(p, s, n), p[n] = 0;
    return p;
}

static void insert(char *s, int at)     /* s, behind line at */
{
    if (dol + 2 >= nline) {
        int n = nline + nline / 2 + 200;
        char **l = realloc(line, n * sizeof *l);
        if (l) line = l;
        int *m = realloc(mark_, n * sizeof *m);
        if (m) mark_ = m;
        if (!l || !m) err();
        nline = n;
    }
    memmove(line + at + 2, line + at + 1, (dol - at) * sizeof *line);
    memmove(mark_ + at + 2, mark_ + at + 1, (dol - at) * sizeof *mark_);
    line[at + 1] = s, mark_[at + 1] = 0;
    dol++;
    for (int i = 0; i < 26; i++) if (marks[i] > at) marks[i]++;
}

static void delete(int a, int b)
{
    int i, n = b - a + 1;
    for (i = a; i <= b; i++) free(line[i]);
    memmove(line + a, line + b + 1, (dol - b) * sizeof *line);
    memmove(mark_ + a, mark_ + b + 1, (dol - b) * sizeof *mark_);
    dol -= n;
    for (i = 0; i < 26; i++)
        if (marks[i] >= a) marks[i] = marks[i] <= b ? 0 : marks[i] - n;
    dot = a > dol ? dol : a;
}

/* ---- regular expressions: ^ $ . [ ] * \( \) \digit, matched as text */

static char *skipset(char *p)
{
    p++;
    if (*p == '^') p++;
    if (*p == ']') p++;
    while (*p && *p != ']') p++;
    return *p ? p + 1 : p;
}

static int one(char *p, int c)          /* does c match the item at p */
{
    int neg = 0, ok = 0, first = 1;
    if (!c) return 0;
    if (*p == '.') return 1;
    if (*p == '\\') return p[1] == c;
    if (*p != '[') return *p == c;
    p++;
    if (*p == '^') neg = 1, p++;
    for (; *p && (first || *p != ']'); p++, first = 0) {
        if (p[1] == '-' && p[2] && p[2] != ']') {
            if (p[0] <= c && c <= p[2]) ok = 1;
            p += 2;
        } else if (*p == c) ok = 1;
    }
    return ok != neg;
}

static char *item(char *p) { return *p == '[' ? skipset(p) : *p == '\\' && p[1] ? p + 2 : p + 1; }

static int here(char *p, char *s)
{
    char *q, *t;
    int k;
    for (;;) {
        if (!*p) { loc2 = s; return 1; }
        if (*p == '$' && !p[1]) { if (*s) return 0; loc2 = s; return 1; }
        if (*p == '\\' && (p[1] == '(' || p[1] == ')')) {
            char **b = p[1] == '(' ? braces : bracee, *old;
            char *r = pat;
            for (k = 1; r < p; r = item(r)) if (*r == '\\' && r[1] == p[1]) k++;
            if (k > 9) return 0;
            old = b[k], b[k] = s;
            if (here(p + 2, s)) return 1;
            b[k] = old;
            return 0;
        }
        if (*p == '\\' && p[1] >= '1' && p[1] <= '9') {
            k = p[1] - '0';
            if (!braces[k] || !bracee[k]) return 0;
            if (strncmp(braces[k], s, bracee[k] - braces[k])) return 0;
            s += bracee[k] - braces[k];
            p += 2;
            continue;
        }
        q = item(p);
        if (*q == '*') {
            for (t = s; one(p, *t & 0377); t++) ;
            for (; t >= s; t--) if (here(q + 1, t)) return 1;
            return 0;
        }
        if (!one(p, *s & 0377)) return 0;
        p = q, s++;
    }
}

static int match(char *s, char *from)   /* in line s, not before `from' */
{
    if (*pat == '^') { if (from != s) return 0; loc1 = s; return here(pat + 1, s); }
    for (;; from++) {
        loc1 = from;
        memset(braces, 0, sizeof braces), memset(bracee, 0, sizeof bracee);
        if (here(pat, from)) return 1;
        if (!*from) return 0;
    }
}

static void getpat(int d)
{
    char b[512];
    int n = 0, c, set = 0, o = 0;
    while ((c = gch()) != d || set) {
        if (c < 0 || c == '\n') { if (set) err(); peekc = c; break; }
        if (n > 508) err();
        if (c == '\\') {
            if ((c = gch()) < 0 || c == '\n') err();
            if (c != d) b[n++] = '\\';
            else if (strchr(".*[$^", c)) b[n++] = '\\';
            if (c == '(') o++;
            if (c == ')' && --o < 0) err();
        } else if (c == '[' && !set) set = 1;
        else if (c == ']' && set && !(b[n-1] == '[' || (b[n-1] == '^' && b[n-2] == '['))) set = 0;
        b[n++] = c;
    }
    if (o > 0) err();
    b[n] = 0;
    if (n) {
        if (b[0] == '*' || b[0] == '^' && b[1] == '*') err();
        strcpy(pat, b);
    } else if (!*pat) err();
}

/* ---- addresses */

static int num(int c)
{
    int n = 0;
    for (; c >= '0' && c <= '9'; c = gch()) n = n * 10 + c - '0';
    peekc = c;
    return n;
}
static int blank(void) { int c; while ((c = gch()) == ' ' || c == '\t') ; return c; }

static int address(int *r)              /* 1 if there is one */
{
    int c = blank(), n, i, any = 1, sg;
    if (c >= '0' && c <= '9') n = num(c);
    else if (c == '.') n = dot;
    else if (c == '$') n = dol;
    else if (c == '\'') {
        c = gch();
        if (c < 'a' || c > 'z' || !(n = marks[c - 'a'])) err();
    } else if (c == '/' || c == '?') {
        getpat(c);
        for (i = 1, n = dot; ; i++) {
            if (i > dol) err();
            if (c == '/') { if (++n > dol) n = 1; } else if (--n < 1) n = dol;
            if (match(line[n], line[n])) break;
        }
    } else if (c == '+' || c == '-' || c == '^') n = dot, peekc = c;
    else { peekc = c; return 0; }
    for (;;) {
        c = blank();
        if (c == '+' || c == '-' || c == '^') {
            sg = c == '+' ? 1 : -1;
            c = blank();
            if (c >= '0' && c <= '9') n += sg * num(c);
            else n += sg, peekc = c;
        } else if (c >= '0' && c <= '9') n += num(c);
        else break;
    }
    peekc = c;
    *r = n;
    return any;
}

static void newline(void)
{
    int c = blank();
    if (c == 'p' || c == 'l') {
        if (gch() != '\n') err();
        lp = c == 'p' ? "p" : "l";
        return;
    }
    if (c != '\n' && c >= 0) err();
}

static void range(int d1, int d2)       /* defaults, and check */
{
    if (!given) a1 = d1, a2 = d2;
    if (a1 < 1 || a1 > a2 || a2 > dol) err();
}
static void none(void) { if (given) err(); }

static void type(char *s, int l)
{
    char b[LB * 2];
    int n = 0, col = 0;
    if (!l) { n = strlen(s); write(1, s, n); write(1, "\n", 1); return; }
    for (; *s; s++) {
        int c = *s & 0377;
        if (col > 68) b[n++] = '\\', b[n++] = '\n', col = 0;
        if (c >= ' ' && c < 0177 && c != '\\') b[n++] = c, col++;
        else if (c == '\t') b[n++] = '\\', b[n++] = 't', col += 2;
        else if (c == '\b') b[n++] = '\\', b[n++] = 'b', col += 2;
        else if (c == '\\') b[n++] = '\\', b[n++] = '\\', col += 2;
        else b[n++] = '\\', b[n++] = '0' + (c >> 6), b[n++] = '0' + (c >> 3 & 7), b[n++] = '0' + (c & 7), col += 4;
        if (n > LB) write(1, b, n), n = 0;
    }
    b[n++] = '\n';
    write(1, b, n);
}

static int getline_(void)               /* a line of text to lb; 0 at the end */
{
    int n = 0, c;
    while ((c = gch()) != '\n') {
        if (c < 0) { if (!n) return 0; break; }
        if (c && n < LB - 1) lb[n++] = c;
    }
    lb[n] = 0;
    if (lb[0] == '.' && !lb[1]) return 0;
    return 1;
}

static void append(int at)
{
    dot = at;
    while (getline_()) insert(keep(lb, strlen(lb)), dot), dot++;
}

static void filename(int comm)
{
    int c = gch(), n = 0;
    char b[65];
    if (c == '\n' || c < 0) {
        if (!*fname && comm != 'f') err();
        strcpy(b, fname);
    } else {
        if (c != ' ' && c != '\t') err();
        c = blank();
        while (c != '\n' && c >= 0) { if (c == ' ' || n > 63) err(); b[n++] = c, c = gch(); }
        b[n] = 0;
        if (!n) err();
    }
    if (!*fname || comm == 'e' || comm == 'f') strcpy(fname, b);
    strcpy(lb, b);
}

static void count(int n)
{
    char b[12];
    int i = 11;
    b[i] = 0;
    b[--i] = '\n';
    do b[--i] = '0' + n % 10; while (n /= 10);
    say(b + i);
}

static void readin(char *f, int at)
{
    char *b, *p, *q;
    int n, ch = 0, len, k;
    static char buf[512];
    int fd = open(f, 0), m = 0, sz = 0;
    if (fd < 0) err();
    b = 0;
    len = 0;
    while ((n = read(fd, buf, 512)) > 0) {
        if (len + n + 1 > sz && !(b = realloc(b, sz = sz * 2 + 8192))) { close(fd); err(); }
        for (k = 0; k < n; k++) if (buf[k]) b[len++] = buf[k];
        m += n;
    }
    close(fd);
    for (p = b; p < b + len; p = q + 1, ch++) {
        for (q = p; q < b + len && *q != '\n'; q++) ;
        if (q - p >= LB) q = p + LB - 1;
        insert(keep(p, q - p), at++);
        if (q < b + len && *q != '\n') q--;
    }
    free(b);
    count(m);
    dot = at;
}

static void writeout(char *f, int a, int b)
{
    static char o[4096];
    int fd = creat(f, 017), n = 0, sum = 0, i;
    char *p;
    if (fd < 0) err();
    for (i = a; i <= b; i++)
        for (p = line[i]; ; p++) {
            if (n == sizeof o) { if (write(fd, o, n) != n) { close(fd); err(); } n = 0; }
            sum++;
            if (!(o[n++] = *p)) { o[n - 1] = '\n'; break; }
        }
    if (n && write(fd, o, n) != n) { close(fd); err(); }
    close(fd);
    count(sum);
}

static void subst(void)
{
    int d = gch(), n = 0, c, all = 0, i, last = 0, any = 0, k;
    char *s, *p, *o, out[LB];
    if (d < 0 || d == '\n' || d == ' ') err();
    getpat(d);
    if (peekc >= 0) err();
    while ((c = gch()) != d) {
        if (c < 0) err();
        if (c == '\n') { if (!globp) { peekc = c; break; } }
        if (n > 508) err();
        if (c == '\\') {
            rhs[n++] = c;
            if ((c = gch()) < 0) err();
        }
        rhs[n++] = c;
    }
    rhs[n] = 0;
    if (c == d) { c = gch(); if (c == 'g') all = 1; else peekc = c; }
    newline();
    range(dot, dot);
    for (i = a1, k = a2; i <= k; i++) {
        s = line[i], o = out;
        p = s;
        n = 0;
        while (match(s, p)) {
            char *q = loc1, *e = loc2;
            n++;
            while (p < q) { if (o > out + LB - 2) err(); *o++ = *p++; }
            for (p = rhs; *p; p++) {
                char *x = 0, *y = 0;
                if (*p == '&') x = q, y = e;
                else if (*p == '\\' && p[1] >= '1' && p[1] <= '9') { p++; x = braces[*p - '0'], y = bracee[*p - '0']; if (!x || !y) err(); }
                else { if (*p == '\\' && p[1]) p++; if (o > out + LB - 2) err(); *o++ = *p; }
                for (; x < y; x++) { if (o > out + LB - 2) err(); *o++ = *x; }
            }
            p = e;
            if (q == e) { if (!*p) break; if (o > out + LB - 2) err(); *o++ = *p++; }
            if (!all || !*p) break;
        }
        if (!n) continue;
        if (strlen(p) + (o - out) >= LB) err();
        strcpy(o, p);
        any = 1;
        /* a newline in it makes two lines */
        for (p = out; (s = strchr(p, '\n')); p = s + 1) {
            *s = 0;
            insert(keep(p, strlen(p)), i - 1);
            i++, k++;
        }
        free(line[i]);
        line[i] = keep(p, strlen(p));
        last = i;
    }
    if (!any) { if (globp) { lp = ""; return; } err(); }
    dot = last;
}

static void command(void)
{
    int c, t, i;
    a1 = a2 = dot, given = 0;
    lp = "";
    for (;;) {
        if (address(&t)) {
            a1 = given ? a2 : t, a2 = t, given++;
            c = blank();
        } else {
            c = blank();
            if ((c == ',' || c == ';') && !given) a2 = 1, given = 1, a1 = 1;
        }
        if (c == ';') dot = a2;
        if (c != ',' && c != ';') break;
        if (address(&t)) a1 = a2, a2 = t, given++;
        else a1 = a2, a2 = dol, given++;
        c = blank();
        if (c != ',' && c != ';') break;
        peekc = -1;
        given = 1;
    }
    if (given && (a1 < 0 || a2 > dol || a1 > a2)) err();
    switch (c) {
    case 'a': newline(); append(a2); break;
    case 'i': newline(); if (a2 < 1 && dol) err(); append(a2 ? a2 - 1 : 0); break;
    case 'c':
        newline(); range(dot, dot);
        t = a1 - 1;
        delete(a1, a2);
        append(t);
        if (dot == t && t < dol) dot = t + (t < 1);
        break;
    case 'd': newline(); range(dot, dot); delete(a1, a2); break;
    case 'e':
        none(); filename(c);
        {
            char f[65];
            strcpy(f, lb);
            if ((t = open(f, 0)) < 0) err();
            close(t);
            if (dol) delete(1, dol);
            dot = 0;
            readin(f, 0);
        }
        break;
    case 'f': none(); filename(c); say(fname); say("\n"); break;
    case 'g': case 'v': {
        int n = 0;
        if (globp) err();
        t = gch();
        if (t < 0 || t == '\n') err();
        getpat(t);
        while ((i = gch()) != '\n' && i >= 0) {
            if (i == '\\') { i = gch(); if (i != '\n') globp_[n++] = '\\'; }
            if (n > 1000 || i < 0) err();
            globp_[n++] = i;
        }
        if (!n) globp_[n++] = 'p';
        globp_[n++] = '\n', globp_[n] = 0;
        if (!given) a1 = 1, a2 = dol;
        if (!dol) break;
        range(1, dol);
        for (i = 1; i <= dol; i++) mark_[i] = i >= a1 && i <= a2 && match(line[i], line[i]) == (c == 'g');
        for (i = 1; i <= dol; )
            if (mark_[i]) {
                mark_[i] = 0, dot = i;
                globp = globp_;
                while (*globp) command();
                globp = 0, peekc = -1;
                i = 1;
            } else i++;
        lp = "";
        break;
    }
    case 'k':
        c = gch();
        if (c < 'a' || c > 'z') err();
        newline();
        if (a2 < 1) err();
        marks[c - 'a'] = a2;
        break;
    case 'm': case 't': {
        char **v;
        int n;
        if (!address(&t)) t = dot;
        newline();
        range(dot, dot);
        if (t < 0 || t > dol || c == 'm' && t >= a1 && t < a2) err();
        n = a2 - a1 + 1;
        if (!(v = malloc(n * sizeof *v))) err();
        for (i = 0; i < n; i++) v[i] = keep(line[a1 + i], strlen(line[a1 + i]));
        if (c == 'm') { i = a1; delete(a1, a2); if (t >= i) t -= n; }
        for (i = 0; i < n; i++) insert(v[i], t++);
        free(v);
        dot = t;
        break;
    }
    case 'n': newline(); range(dot, dot);
        for (i = a1; i <= a2; i++) { char b[12]; int j = 11, q = i; b[j] = 0; b[--j] = '\t';
            do b[--j] = '0' + q % 10; while (q /= 10); say(b + j); type(line[i], 0); }
        dot = a2; break;
    case 'l': case 'p': newline(); range(dot, dot);
        for (i = a1; i <= a2; i++) dot = i, type(line[i], c == 'l');
        break;
    case 'q':
        none();
        newline();
        exit(0);
    case 'r': filename(c); if (!given) a2 = dol; {
            char f[65];
            strcpy(f, lb);
            readin(f, a2);
        } break;
    case 's': subst(); break;
    case 'w': filename(c);
        if (!given) a1 = 1, a2 = dol;
        if (dol && a1 < 1) err();
        { char f[65]; strcpy(f, lb); writeout(f, a1, a2); }
        break;
    case '=': newline(); if (!given) a2 = dol; count(a2); break;
    case '!': {
        char *av[4], b[256];
        none();
        for (i = 0; (c = gch()) != '\n' && c >= 0; ) if (i < 250) b[i++] = c;
        b[i++] = '\n';
        if ((t = creat("/tmp/edshx", 017)) < 0) err();
        write(t, b, i), close(t);
        av[0] = "sh", av[1] = "/tmp/edshx", av[2] = 0;
        intr(0);
        call("/bin/sh", av);
        intr(onintr);
        unlink("/tmp/edshx");
        say("!\n");
        break;
    }
    case '\n':
        if (!given) a2 = dot + 1;
        if (a2 < 1 || a2 > dol) err();
        type(line[dot = a2], 0);
        break;
    case -1:
        if (globp) return;
        exit(0);
    default: err();
    }
    if (*lp && dol) { if (dot < 1) err(); type(line[dot], *lp == 'l'); }
}

int main(int argc, char **argv)
{
    int m[3];
    if (argc > 1 && !strcmp(argv[1], "-")) argc--, argv++;
    nline = 200;
    line = calloc(nline, sizeof *line), mark_ = calloc(nline, sizeof *mark_);
    quit(0);
    if (argc > 1) {
        strncpy(fname, argv[1], 64);
        if (!setjmp(top)) readin(fname, 0);
    }
    if (setjmp(top)) {                  /* drop the rest of the bad line */
        while (ic < in && ib[ic - 1] != '\n') ic++;
    }
    intr(onintr);
    peekc = -1;
    for (;;) {
        command();
    }
}
