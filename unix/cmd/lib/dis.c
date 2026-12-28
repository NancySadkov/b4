#include <stdio.h>
#include <string.h>
#include "b4isa.h"
#include "dis.h"
static const char *fn[B4_NFUNC];
unsigned dis(unsigned a, int (*nib)(unsigned), char *out, unsigned *num, int *isnum)
{
    unsigned v = 0, b = 1;
    int c = nib(a++);
#define X(id, name) fn[id] = #name;
    if (!fn[4]) { B4_FUNCS(X)
#undef X
#define X(id, name, body) fn[id] = #name;
        B4_DEFS(X) }
    *isnum = 0;
    if (c < 0) { strcpy(out, "?"); return a; }
    if (c) { out[0] = "0+-*$=?!,:.@[]<>"[c], out[1] = 0; return a; }
    while ((c = nib(a)) >= 0 && c < 10) v = v * 10 + c, b *= 10, a++;
    a++;
    if (c != BCD_N && c != BCD_P) { strcpy(out, "?"); return a; }
    if (c == BCD_P) v += b;
    *num = v, *isnum = 1;
    if (nib(a) == C_RUN) {
        *isnum = 2;
        if (v < B4_NFUNC && fn[v]) sprintf(out, ".%s", fn[v]), *isnum = 0;
        else sprintf(out, "%x .", v);
        return a + 1;
    }
    sprintf(out, "%d", (int)v);
    return a;
}
