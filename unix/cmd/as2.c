/* as2 -- second pass of the assembler: the object becomes a.out, linked
   if it has no undefined symbols and has a place to start */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
static int undef, start;
static void f(char *nm, struct obj *o)
{
    int i;
    for (i = 0; i < o->nsym; i++) {
        if (o->sym[i].type == 'U') undef++;
        if (o->sym[i].type == 'T' && !strcmp(o->sym[i].name, "_start")) start++;
    }
}
int main(int argc, char **argv)
{
    char *av[8];
    int a, b;
    if (argc != 2 || eachobj(argv[1], f)) return 1;
    unlink("a.out");
    if (!undef && start) {
        av[0] = "tcc", av[1] = "-nostdlib", av[2] = "-o", av[3] = "a.out", av[4] = argv[1], av[5] = 0;
        return call("/bin/tcc", av) != 0;
    }
    if ((a = open(argv[1], 0)) < 0 || (b = creat("a.out", 017)) < 0 || copyfd(a, b)) { printf("cannot make a.out\n"); return 1; }
    return 0;
}
