/* ld -- link editor: ld [-s] [-r] [-u sym] [-lx] [-o file] name ...
   a.out is made; -l alone is -lc.  The work is done by tcc. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char *av[200];
    int i, n = 0, o = 0;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    if (argc > 180) { printf("too many arguments\n"); return 1; }
    av[n++] = "tcc", av[n++] = "-nostdlib";
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-l")) { av[n++] = "-lc"; continue; }
        if (!strcmp(argv[i], "-x") || !strcmp(argv[i], "-n") || !strcmp(argv[i], "-a")) continue;
        if (!strcmp(argv[i], "-u") && i + 1 < argc) { i++; continue; }
        if (!strncmp(argv[i], "-o", 2)) o = 1;
        av[n++] = argv[i];
    }
    if (!o) av[n++] = "-o", av[n++] = "a.out";
    av[n] = 0;
    execv("/bin/tcc", av);
    printf("Can't find /bin/tcc\n");
    return 1;
}
