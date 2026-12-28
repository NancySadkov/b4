/* nm -- symbols of objects: nm [-gun] [file ...] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "cmd.h"
static int many, g, u, num;
static int cmp(const void *a, const void *b)
{
    const struct sym *x = a, *y = b;
    if (num && x->value != y->value) return x->value < y->value ? -1 : 1;
    return strcmp(x->name, y->name);
}
static void f(char *nm, struct obj *o)
{
    int i;
    if (many) printf("\n%s:\n", nm);
    if (!o->nsym) { printf("%s: no name list\n", nm); return; }
    qsort(o->sym, o->nsym, sizeof *o->sym, cmp);
    for (i = 0; i < o->nsym; i++) {
        struct sym *s = &o->sym[i];
        if (u) { if (s->type == 'U') printf("%s\n", s->name); continue; }
        if (g && s->type >= 'a') continue;
        if (s->type == 'U') printf("         U %s\n", s->name);
        else printf("%08x %c %s\n", s->value, s->type, s->name);
    }
}
int main(int argc, char **argv)
{
    int bad = 0;
    char *p;
    if (*lastname(argv[0]) == 'u') u = 1;           /* also called un */
    for (; argc > 1 && argv[1][0] == '-'; argc--, argv++)
        for (p = argv[1] + 1; *p; p++) if (*p == 'g') g = 1; else if (*p == 'u') u = 1; else if (*p == 'n') num = 1;
    if (argc < 2) return eachobj("a.out", f) != 0;
    many = argc > 2;
    for (; argc > 1; argc--, argv++) {
        int l = 0;
        unsigned char *b = readfile(argv[1], &l);
        if (b && l > 8 && b[0] == '!') many = 1;
        free(b);
        bad |= eachobj(argv[1], f);
    }
    return bad != 0;
}
