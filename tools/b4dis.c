/* b4dis -- print the code of a b4 executable
   usage: b4dis file [symbol] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../emu/b4isa.h"

static const char *fnn[B4_NFUNC];
static unsigned char *m;
static struct b4_exec h;
static struct b4_nlist *sy;
static int ns;

static const char *look(unsigned v, int exact)
{
    static char b[64];
    int i, best = -1;
    for (i = 0; i < ns; i++)
        if ((sy[i].type & 7) != 1 && sy[i].value <= v && (best < 0 || sy[i].value > sy[best].value))
            best = i;
    if (best < 0 || (exact && sy[best].value != v)) return 0;
    if (sy[best].value == v) sprintf(b, "%.16s", sy[best].name);
    else sprintf(b, "%.16s+%u", sy[best].name, v - sy[best].value);
    return b;
}

int main(int argc, char **argv)
{
    unsigned n, end, i, c, line = -1, from = 0;
    FILE *f;
    const char *s;
#define X(id, name) fnn[id] = #name;
    B4_FUNCS(X)
#undef X
#define X(id, name, body) fnn[id] = #name;
    B4_DEFS(X)
    if (argc < 2 || !(f = fopen(argv[1], "rb"))) { fprintf(stderr, "usage: b4dis file [symbol]\n"); return 1; }
    fread(&h, sizeof h, 1, f);
    m = malloc(h.text + h.data);
    fread(m, 1, h.text + h.data, f);
    sy = malloc(h.syms + 1);
    ns = fread(sy, sizeof *sy, h.syms / sizeof *sy, f);
    n = 0, end = h.text * 2;
    if (argc > 2) {
        for (i = 0; i < ns && strncmp(sy[i].name, argv[2], 16); i++);
        if (i == ns) { fprintf(stderr, "no such symbol\n"); return 1; }
        n = from = (sy[i].value - h.base) * 2;
    }
    while (n < end) {
#define NIB(k) (m[(k) / 2] >> ((k) & 1) * 4 & 15)
        if (!(n & 1) && (s = look(h.base + n / 2, 1))) {
            if (n > from && argc > 2) break;
            printf("\n%s:", s), line = -1;
        }
        if (line == -1 || n - line >= 32)
            printf("\n%6x%c ", h.base + n / 2, n & 1 ? '\'' : ' '), line = n;
        c = NIB(n); n++;
        if (c == C_BCD) {
            unsigned v = 0, b = 1;
            while (n < end && (c = NIB(n)) < 10) v = v * 10 + c, b *= 10, n++;
            n++;
            if (c == BCD_P) v += b;
            if (n < end && NIB(n) == C_RUN) {
                n++;
                if (v < B4_NFUNC && fnn[v]) {
                    printf(".%s ", fnn[v]);
                    if (v == 20) line = -1;
                }
                else printf(".%s ", v >= B4_NUSER && look(v, 0) ? look(v, 0) : "?");
            } else if (v >= h.base && (s = look(v, 0))) printf("%s ", s);
            else printf("%u ", v);
        } else printf("%c ", "0+-*$=?!,:.@[]<>"[c]);
    }
    printf("\n");
    return 0;
}
