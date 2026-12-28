/* size -- text+data+bss=sum of objects, decimal and octal */
#include <stdio.h>
#include "cmd.h"
static int many;
static void f(char *nm, struct obj *o)
{
    int s = o->text + o->data + o->bss;
    if (many) printf("%s: ", nm);
    printf("%d+%d+%d=%d (0%o)\n", o->text, o->data, o->bss, s, s);
}
int main(int argc, char **argv)
{
    int i, bad = 0;
    many = argc > 2;
    if (argc < 2) return eachobj("a.out", f) != 0;
    for (i = 1; i < argc; i++) {
        int l = 0;
        unsigned char *b = readfile(argv[i], &l);
        if (b && l > 8 && b[0] == '!') many = 1;
        bad |= eachobj(argv[i], f);
    }
    return bad != 0;
}
