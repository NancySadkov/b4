/* roff -- format text: roff [+n] [-n] [-s] name ... */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include "cmd.h"

#define LL 512
static int pl = 66, ll = 65, tl = 65, in_, ti = -1, po, ls1 = 1, fi = 1, ad = 1, ce, ul;
static int m1 = 2, m2 = 2, m3 = 1, m4 = 3, page = 1, line, npage = -1;
static int hy = 1, nn, num, ro, cc = '.', tc = ' ', skipb, started;
static int tab[20] = { 9, 17, 25, 33, 41, 49, 57, 65, 73, 81 }, ntab = 10;
static char eh[LL], oh[LL], ef[LL], of[LL];
static int from = 1, to = 9999, stop;
static char ob[LL * 2], uls[LL];  /* the line being filled */
static int olen, nwords;
static struct mac { char nm[3]; char *b; struct mac *next; } *macs;
static struct src { FILE *f; char *s; struct src *up; } *src;
static unsigned char trans[256];

static void pc(int c) { if (page >= from && page <= to) putchar(c); }

static void title(char *t)              /* 'left'center'right' with % the page */
{
    char part[3][LL], pg[16], o[LL * 2];
    int i, d, k, n;
    if (!*t) { pc('\n'); return; }
    d = *t++;
    if (ro) {
        static char *r[] = { "m","cm","d","cd","c","xc","l","xl","x","ix","v","iv","i" };
        static int v[] = { 1000,900,500,400,100,90,50,40,10,9,5,4,1 };
        for (pg[0] = 0, n = page, i = 0; i < 13 && strlen(pg) < 12; i++) while (n >= v[i] && strlen(pg) < 12) strcat(pg, r[i]), n -= v[i];
    } else sprintf(pg, "%d", page);
    for (i = 0; i < 3; i++) {
        for (k = 0; *t && *t != d; t++) {
            if (*t == '%') { strcpy(part[i] + k, pg), k += strlen(pg); }
            else part[i][k++] = *t;
            if (k > 400) k = 400;
        }
        part[i][k] = 0;
        if (*t) t++;
    }
    memset(o, ' ', sizeof o);
    memcpy(o, part[0], strlen(part[0]));
    k = (tl - (int)strlen(part[1])) / 2;
    if (k < 0) k = 0;
    memcpy(o + k, part[1], strlen(part[1]));
    n = tl - strlen(part[2]);
    if (n < 0) n = 0;
    memcpy(o + n, part[2], strlen(part[2]));
    for (n = sizeof o; n && o[n - 1] == ' '; n--) ;
    if (n) for (i = 0; i < po; i++) pc(' ');
    for (i = 0; i < n; i++) pc(o[i]);
    pc('\n');
}

static void top(void)
{
    int i;
    if (page > to) exit(0);
    if (stop && page >= from) { fflush(stdout); getc(stdin); }
    started = 1;
    if (npage >= 0) page = npage, npage = -1;
    for (i = 0; i < m1; i++) pc('\n');
    title(page & 1 ? oh : eh);
    for (i = 0; i < m2; i++) pc('\n');
    line = m1 + 1 + m2;
}
static void bottom(void)
{
    int i;
    if (!started) return;
    for (; line < pl - m3 - 1 - m4; line++) pc('\n');
    for (i = 0; i < m3; i++) pc('\n');
    title(page & 1 ? of : ef);
    for (i = 0; i < m4; i++) pc('\n');
    line = 0, page++;
}
static void need(void) { if (!line) top(); }
static void nl(void) { pc('\n'); if (++line >= pl - m3 - 1 - m4) bottom(); }
static void space(int n) { if (!n) return; need(); while (n-- && line) nl(); }

static void put(char *s, char *u, int n)    /* one line of output */
{
    int i;
    need();
    while (n && s[n - 1] == ' ') n--;
    if (nn) {
        if (n) { char b[12]; num++; sprintf(b, "%3d ", num); for (i = 0; i < po; i++) pc(' '); for (i = 0; b[i]; i++) pc(b[i]); }
    } else if (n) for (i = 0; i < po; i++) pc(' ');
    for (i = 0; i < n; i++) {
        if (u[i]) pc('_'), pc('\b');
        pc(s[i] == 1 ? ' ' : trans[(unsigned char)s[i]]);
    }
    nl();
    for (i = 1; i < ls1 && line; i++) nl();
}

static int indent(void) { int i = ti >= 0 ? ti : in_; return i < ll ? i : 0; }

static void flushl(int just)
{
    static int side;
    char o[LL * 3], u[LL * 3];
    int i, n = 0, ex, gaps = 0, g = 0, lead;
    if (!olen) return;
    lead = indent();
    for (i = 0; i < lead; i++) o[n] = ' ', u[n++] = 0;
    while (olen && ob[olen - 1] == ' ') olen--;
    for (i = 0; ob[i] == ' '; i++) ;
    for (; i < olen; i++) if (ob[i] == ' ' && ob[i - 1] != ' ') gaps++;
    ex = just && ad ? ll - lead - olen : 0;
    if (ex < 0) ex = 0;
    side = !side;
    for (i = 0; i < olen; i++) {
        o[n] = ob[i], u[n++] = uls[i];
        if (ex && gaps && ob[i] == ' ' && (i == 0 || ob[i - 1] != ' ')) {
            int a = ex / gaps, r = ex % gaps;
            if (side ? g < r : g >= gaps - r) a++;
            g++;
            while (a-- && n < sizeof o - 1) o[n] = ' ', u[n++] = 0;
        }
    }
    olen = 0, nwords = 0, ti = -1;
    put(o, u, n);
}
static void brk(void) { flushl(0); ti = -1; }

/* ---- hyphenation: by the endings in /etc/suftab, else between letters
   that are seldom together */
static char *suf[200];
static int nsuf = -1;
static void rdsuf(void)
{
    FILE *f = fopen("/etc/suftab", "r");
    char b[64];
    nsuf = 0;
    if (!f) return;
    while (nsuf < 200 && fgets(b, sizeof b, f)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0] == '-' && b[1]) strcpy(suf[nsuf++] = malloc(strlen(b)), b + 1);
    }
    fclose(f);
}
static int vowel(int c) { return c && strchr("aeiouy", tolower(c)) != 0; }
static int hyphen(char *s, int n, int room) /* at most room-1 letters; 0: no */
{
    int e, i, k, best = 0, b;
    if (nsuf < 0) rdsuf();
    for (b = 0; b < n && !isalpha(s[b]); b++) ;
    for (e = b; e < n && isalpha(s[e]); e++) ;
    if (e - b < 5) return 0;
    for (i = e; i > b + 2; ) {          /* strip endings one after another */
        for (k = 0; k < nsuf; k++) {
            int l = strlen(suf[k]), q, v = 0;
            if (i - b < l + 2) continue;
            for (q = 0; q < l && tolower(s[i - l + q]) == suf[k][q]; q++) ;
            if (q < l) continue;
            for (q = b; q < i - l; q++) v |= vowel(s[q]);
            if (v) break;
        }
        if (k == nsuf) break;
        i -= strlen(suf[k]);
        if (e - i >= 2 && i < room && i > best) best = i;
    }
    if (hy > 1 || !best)
        for (e = i, i = b + 2; i < e - 2; i++)      /* v c - c v */
            if (vowel(s[i - 2]) && !vowel(s[i - 1]) && !vowel(s[i]) && vowel(s[i + 1]) && i < room
                && !(strchr("sct", tolower(s[i - 1])) && tolower(s[i]) == 'h') && !(tolower(s[i-1]) == 'c' && tolower(s[i]) == 'k')) {
                if (i > best) best = i;
            }
    return best;
}

static void word(char *s, int n, int u) /* into the line that is filled */
{
    int sp, i, room;
    for (;;) {
        sp = olen > 0;
        if (olen && (ob[olen - 1] == '.' || ob[olen - 1] == '?' || ob[olen - 1] == '!') && skipb) sp = 2;
        room = ll - indent() - olen - sp;
        if (n <= room || !olen && n >= LL - 2) break;
        i = hy ? hyphen(s, n, room) : 0;
        if (i > 1) {
            while (sp--) uls[olen] = 0, ob[olen++] = ' ';
            memset(uls + olen, u, i);
            memcpy(ob + olen, s, i), olen += i;
            uls[olen] = 0, ob[olen++] = '-';
            s += i, n -= i;
            flushl(1);
            skipb = 0;
            continue;
        }
        if (!olen) break;
        flushl(1);
        skipb = 0;
    }
    if (olen + sp + n > LL - 2) return;
    while (sp--) uls[olen] = 0, ob[olen++] = ' ';
    memset(uls + olen, u, n);
    memcpy(ob + olen, s, n), olen += n;
    nwords++, skipb = 0;
}

static int getln(char *b)
{
    struct src *u;
    int n, c;
    while (src) {
        n = 0;
        if (src->f) {
            while ((c = getc(src->f)) >= 0 && c != '\n') if (n < LL - 1) b[n++] = c;
            b[n] = 0;
            if (c >= 0 || n) return 1;
        } else if (*src->s) {
            while ((c = *src->s) && (src->s++, c != '\n')) if (n < LL - 1) b[n++] = c;
            b[n] = 0;
            return 1;
        }
        if (src->f && src->f != stdin) fclose(src->f);
        u = src->up, free(src), src = u;
    }
    return 0;
}
static void push(FILE *f, char *s)
{
    struct src *n = calloc(1, sizeof *n), *q;
    int d = 0;
    for (q = src; q; q = q->up) d++;
    if (!n || d > 20) { fprintf(stderr, "roff: too deep\n"); exit(1); }
    n->f = f, n->s = s, n->up = src, src = n;
}

static char *arg(char *s) { while (*s && *s != ' ' && *s != '\t') s++; while (*s == ' ' || *s == '\t') s++; return s; }
static int val(char *s, int old, int dflt)
{
    int n, sg = 0;
    if (*s == '+') sg = 1, s++; else if (*s == '-') sg = -1, s++;
    if (!isdigit(*s)) return dflt;
    n = atoi(s);
    if (n > 9999) n = 9999;
    n = sg ? old + sg * n : n;
    return n < 0 ? 0 : n;
}

static void text(char *b)
{
    char x[LL * 2];
    int i, n = 0, u = 0, k;
    for (i = 0; b[i] && n < LL - 2; i++) {
        if (b[i] == '\\' && b[i + 1]) { i++; x[n++] = b[i] == ' ' ? 1 : b[i]; continue; }
        if (b[i] == '\t') {
            int c = n + indent() + 1;
            if (fi) c = n + olen + 1;
            for (k = 0; k < ntab && tab[k] <= c; k++) ;
            k = k < ntab ? tab[k] - c : 1;
            while (k-- > 0 && n < LL - 2) x[n++] = tc == ' ' ? 1 : tc;
            continue;
        }
        x[n++] = b[i];
    }
    x[n] = 0;
    if (ul) ul--, u = 1;
    if (!n) { brk(); need(); nl(); return; }
    if (ce) {
        int l;
        char o[LL * 3], q[LL * 3];
        ce--;
        for (i = 0; x[i] == ' '; i++) ;
        n -= i;
        l = (ll - in_ - n) / 2 + in_;
        if (l < 0) l = 0;
        memset(o, ' ', l), memset(q, 0, l);
        memcpy(o + l, x + i, n);
        for (k = 0; k < n; k++) q[l + k] = u && isalnum(x[i + k]);
        put(o, q, l + n);
        return;
    }
    if (!fi) {
        brk();
        for (k = 0; k < n; k++) uls[k] = u && isalnum(x[k]), ob[k] = x[k];
        olen = n;
        k = ad, ad = 0;
        flushl(0);
        ad = k;
        return;
    }
    if (x[0] == ' ') {
        brk();
        for (i = 0; x[i] == ' '; i++) uls[olen] = 0, ob[olen++] = 1;
        /* the blanks stand: they are part of the first word */
        for (k = i; x[k] && x[k] != ' '; k++) ;
        if (olen + k - i < LL) { memset(uls + olen, u, k - i); memcpy(ob + olen, x + i, k - i), olen += k - i; }
        i = k, nwords = 1;
    } else i = 0;
    while (x[i]) {
        while (x[i] == ' ') i++;
        if (!x[i]) break;
        for (k = i; x[k] && x[k] != ' '; k++) ;
        word(x + i, k - i, u);
        i = k;
    }
    if (n && strchr(".?!", x[n - 1])) skipb = 1;
}

static void mkargs(char *body, char *a)     /* call of a macro: \1 to \9 */
{
    char av[9][128], *o, *s, *q;
    int n = 0, m = 1, k;
    memset(av, 0, sizeof av);
    while (*a && n < 9) {
        for (k = 0; *a && *a != ' '; a++) if (k < 127) av[n][k++] = *a;
        while (*a == ' ') a++;
        n++;
    }
    for (s = body; *s; s++) m += *s == '\\' ? 128 : 1;
    if (!(o = q = malloc(m))) return;
    for (s = body; *s; s++)
        if (*s == '\\' && s[1] >= '1' && s[1] <= '9') { strcpy(q, av[s[1] - '1']), q += strlen(q), s++; }
        else *q++ = *s;
    *q = 0;
    push(0, o);
}

static void request(char *b)
{
    char c[3] = { 0 }, *a, ln[LL];
    struct mac *m;
    int i, n;
    if (b[1]) { c[0] = b[1]; if (b[2] && b[2] != ' ') c[1] = b[2]; }
    a = arg(b);
#define IS(x) (!strcmp(c, x))
    for (m = macs; m; m = m->next) if (!strcmp(m->nm, c)) { mkargs(m->b, a); return; }
    if (IS("ad")) brk(), ad = 1;
    else if (IS("na")) brk(), ad = 0;
    else if (IS("ar")) ro = 0;
    else if (IS("ro")) ro = 1;
    else if (IS("br")) brk();
    else if (IS("bl")) brk(), n = val(a, 0, 1), need(), (line + n >= pl - m3 - 1 - m4 ? bottom() : space(n));
    else if (IS("sp")) brk(), space(val(a, 0, 1));
    else if (IS("bp") || IS("pa")) { brk(); if (line) bottom(); if (*a) npage = val(a, page, page); if (npage >= 0 && !line) page = npage, npage = -1; }
    else if (IS("cc")) cc = *a ? *a : '.';
    else if (IS("ce")) brk(), ce = val(a, 0, 1);
    else if (IS("ds")) brk(), ls1 = 2;
    else if (IS("ss")) brk(), ls1 = 1;
    else if (IS("ls")) brk(), ls1 = val(a, ls1, 1), ls1 += !ls1;
    else if (IS("he")) strcpy(eh, a), strcpy(oh, a);
    else if (IS("fo")) strcpy(ef, a), strcpy(of, a);
    else if (IS("eh")) strcpy(eh, a);
    else if (IS("oh")) strcpy(oh, a);
    else if (IS("ef")) strcpy(ef, a);
    else if (IS("of")) strcpy(of, a);
    else if (IS("fi")) brk(), fi = 1;
    else if (IS("nf")) brk(), fi = 0;
    else if (IS("hc") || IS("hx")) ;
    else if (IS("hy")) hy = val(a, 0, 1);
    else if (IS("ig")) { while (getln(ln) && !(ln[0] == cc && ln[1] == '.')) ; }
    else if (IS("in")) brk(), in_ = val(a, in_, 0), in_ = in_ >= ll ? 0 : in_;
    else if (IS("ix")) in_ = val(a, in_, 0), in_ = in_ >= ll ? 0 : in_;
    else if (IS("li")) { for (n = val(a, 0, 1); n-- && getln(ln); ) text(ln); }
    else if (IS("ll")) { n = val(a, ll, 65); if (n > 0 && n < LL - 2) ll = tl = n; if (in_ >= ll) in_ = 0; }
    else if (IS("lt")) { n = val(a, tl, 65); if (n > 0 && n < LL - 2) tl = n; }
    else if (IS("m1")) m1 = val(a, m1, 2);
    else if (IS("m2")) m2 = val(a, m2, 2);
    else if (IS("m3")) m3 = val(a, m3, 1);
    else if (IS("m4")) m4 = val(a, m4, 3);
    else if (IS("ne")) { brk(); need(); if (line + val(a, 0, 1) > pl - m3 - 1 - m4) bottom(); }
    else if (IS("nn") || IS("ni")) nn = 0;
    else if (IS("n1") || IS("n2")) nn = 1, num = val(a, 0, 1) - 1;
    else if (IS("nx")) { FILE *f = fopen(a, "r"); if (f) { while (src) { struct src *u = src->up; if (src->f && src->f != stdin) fclose(src->f); free(src), src = u; } push(f, 0); } }
    else if (IS("so")) { FILE *f = fopen(a, "r"); if (f) push(f, 0); }
    else if (IS("pl")) { brk(); n = val(a, pl, 66); if (n > 10 && n < 1000) pl = n; }
    else if (IS("po")) brk(), po = val(a, po, 0), po = po > 200 ? 0 : po;
    else if (IS("sk")) { brk(); if (line) bottom(); for (n = val(a, 0, 1); n--; ) top(), bottom(); }
    else if (IS("ta")) { for (ntab = 0; *a && ntab < 20; a = arg(a)) if (atoi(a) > 0) tab[ntab++] = atoi(a); }
    else if (IS("tc")) tc = *a ? *a : ' ';
    else if (IS("ti")) brk(), ti = val(a, in_, 0);
    else if (IS("tr")) { for (; *a; a += 2) { trans[(unsigned char)*a] = a[1] ? a[1] : ' '; if (!a[1]) break; } }
    else if (IS("ul")) ul = val(a, 0, 1);
    else if (IS("un")) brk(), n = val(a, 0, 0), ti = in_ - n < 0 ? 0 : in_ - n;
    else if (IS("de")) {
        char *t = malloc(1);
        m = calloc(1, sizeof *m);
        strncpy(m->nm, a, 2);
        for (n = 0; getln(ln) && !(ln[0] == cc && ln[1] == '.'); ) {
            i = strlen(ln);
            if (!(t = realloc(t, n + i + 2))) exit(1);
            memcpy(t + n, ln, i), n += i, t[n++] = '\n';
        }
        t[n] = 0;
        m->b = t, m->next = macs, macs = m;
    }
}

int main(int argc, char **argv)
{
    int i, any = 0;
    char b[LL];
    FILE *f;
    for (i = 0; i < 256; i++) trans[i] = i;
    for (i = 1; i < argc || !any; i++) {
        if (i < argc && argv[i][0] == '+') { from = atoi(argv[i] + 1); continue; }
        if (i < argc && argv[i][0] == '-' && argv[i][1]) {
            if (isdigit(argv[i][1])) to = atoi(argv[i] + 1); else if (argv[i][1] == 's') stop = 1;
            continue;
        }
        any = 1;
        f = i < argc && strcmp(argv[i], "-") ? fopen(argv[i], "r") : stdin;
        if (!f) { fprintf(stderr, "%s ?\n", argv[i]); continue; }
        push(f, 0);
        while (getln(b)) {
            if (b[0] == cc) request(b);
            else text(b);
        }
    }
    brk();
    if (line) bottom();
    return 0;
}
