/* read symbols and sizes of what tcc makes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "cmd.h"

typedef unsigned char u8;
#define W(p) (*(unsigned *)(p))
#define H(p) (*(unsigned short *)(p))

unsigned char *readfile(const char *f, int *len)
{
    FILE *fp = fopen(f, "r");
    int n = 0, m = 0, k;
    u8 *b = 0, *c;
    if (!fp) return 0;
    do {
        if (n + 4096 > m) {
            m = m ? 2 * m : 16384;
            if (!(c = realloc(b, m + 1))) { free(b); fclose(fp); return 0; }
            b = c;
        }
        k = fread(b + n, 1, m - n, fp);
        n += k;
    } while (k > 0);
    k = ferror(fp);
    fclose(fp);
    if (k) { free(b); return 0; }
    b[n] = 0;
    *len = n;
    return b;
}

int readobj(const u8 *b, int len, struct obj *o)
{
    unsigned i, n, off, str, ssz;
    const u8 *s;
    memset(o, 0, sizeof *o);
    if (len >= 32 && W(b) == 0407) {
        o->text = W(b + 4), o->data = W(b + 8), o->bss = W(b + 12), o->base = W(b + 24);
        n = W(b + 16) / 24;
        off = 32 + o->text + o->data;
        if (o->text > len || o->data > len || off > len || n > (len - off) / 24) return -1;
        if (!(o->sym = malloc((n + 1) * sizeof *o->sym))) return -1;
        for (i = 0; i < n; i++) {
            char *nm = malloc(17);
            int t = W(b + off + i * 24 + 16);
            if (!nm) return -1;
            memcpy(nm, b + off + i * 24, 16), nm[16] = 0;
            o->sym[i].name = nm;
            o->sym[i].value = W(b + off + i * 24 + 20);
            o->sym[i].type = "UATDB???"[t & 7] | (t & 040 ? 0 : 040);
        }
        o->nsym = n;
        return 0;
    }
    if (len < 52 || memcmp(b, "\177ELF\1", 5)) return -1;
    {
        unsigned sh = W(b + 32), shn = H(b + 48), ty, fl, sz;
        if (sh > len || shn > (len - sh) / 40) return -1;
        o->rel = 1;
#define SH(i, k) W(b + sh + (i) * 40 + 4 * (k))
        for (i = 0; i < shn; i++) {
            ty = SH(i, 1), fl = SH(i, 2), sz = SH(i, 5);
            if (!(fl & 2)) continue;
            if (ty == 8) o->bss += sz;
            else if (fl & 4) o->text += sz;
            else o->data += sz;
        }
        for (i = 0; i < shn && SH(i, 1) != 2; i++) ;
        if (i == shn) return 0;
        off = SH(i, 4), n = SH(i, 5) / 16;
        if (SH(i, 6) >= shn || off > len || n > (len - off) / 16) return -1;
        str = SH(SH(i, 6), 4), ssz = SH(SH(i, 6), 5);
        if (str > len || ssz > len - str || (ssz && b[str + ssz - 1])) return -1;
        if (!(o->sym = malloc((n + 1) * sizeof *o->sym))) return -1;
        for (i = 1; i < n; i++) {
            unsigned x, info;
            s = b + off + i * 16;
            x = H(s + 14), info = s[12];
            if (W(s) >= ssz || (info & 15) >= 3 || !b[str + W(s)]) continue;
            o->sym[o->nsym].name = (char *)b + str + W(s);
            o->sym[o->nsym].value = W(s + 4);
            if (!x) ty = 'U';
            else if (x == 0xfff2) ty = 'C';
            else if (x >= shn) ty = 'A';
            else ty = SH(x, 1) == 8 ? 'B' : SH(x, 2) & 4 ? 'T' : 'D';
            o->sym[o->nsym++].type = ty | (info >> 4 ? 0 : 040);
        }
    }
    return 0;
}

int eachobj(char *file, void (*f)(char *, struct obj *))
{
    int len, at, n;
    u8 *b = readfile(file, &len);
    struct obj o;
    char nm[20];
    if (!b) { printf("%s not found\n", file); return -1; }
    if (len < 8 || memcmp(b, "!<arch>\n", 8)) {
        if (readobj(b, len, &o) < 0) { printf("Bad format: %s\n", file); return -1; }
        f(file, &o);
        return 0;
    }
    for (at = 8; at + 60 <= len; at += 60 + n + (n & 1)) {
        u8 *m;
        n = atoi((char *)b + at + 48);
        if (n < 0 || n > len - at - 60) break;
        memcpy(nm, b + at, 16), nm[16] = 0;
        if (nm[0] == '/') continue;
        if (strchr(nm, '/')) *strchr(nm, '/') = 0;
        /* the members are not aligned as the words in them want it */
        if (!(m = malloc(n + 1))) return -1;
        memcpy(m, b + at + 60, n);
        if (readobj(m, n, &o) == 0) f(nm, &o);
    }
    return 0;
}
