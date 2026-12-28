/* as -- assembler: as [-] name ...
   The sources are read as one.  The first pass is that of tcc, /etc/as2
   links the result: a.out can run if nothing is undefined. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    static char src[] = "/tmp/atma.s", obj[] = "/tmp/atma.o";
    char *av[8];
    int i, f, g;
    if (argc > 1 && !strcmp(argv[1], "-")) argc--, argv++;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    unlink("a.out");
    for (; (f = open(src, 0)) >= 0 && src[8] < 'z'; close(f)) obj[8] = ++src[8];
    if ((g = creat(src, 017)) < 0) { printf("cannot make %s\n", src); return 1; }
    for (i = 1; i < argc; i++) {
        if ((f = open(argv[i], 0)) < 0) { printf("%s ?\n", argv[i]); unlink(src); return 1; }
        copyfd(f, g);
        close(f);
        write(g, "\n", 1);
    }
    close(g);
    av[0] = "tcc", av[1] = "-c", av[2] = "-o", av[3] = obj, av[4] = src, av[5] = 0;
    i = call("/bin/tcc", av);
    unlink(src);
    if (i) { unlink(obj); return 1; }
    av[0] = "as2", av[1] = obj, av[2] = 0;
    i = call("/etc/as2", av);
    unlink(obj);
    return i;
}
