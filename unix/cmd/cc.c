/* cc -- C command: cc [-c] [flags] name ...
   Several files are named as they are compiled; objects are kept when
   there is more than one source, as always.  The compiler is /bin/tcc. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char **fl = calloc(argc + 8, sizeof *fl), **ll = calloc(argc + 8, sizeof *ll), **av = calloc(2 * argc + 8, sizeof *av);
    int i, j, k, nf = 0, nl = 0, nc = 0, c = 0, o = 0, bad = 0;
    char *p, *t;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc; i++) {
        p = argv[i], k = strlen(p);
        if (k > 2 && *p != '-' && !strcmp(p + k - 2, ".c")) nc++;
        else if (!strncmp(p, "-o", 2)) o = 1;
    }
    if (nc < 2 || o) {                  /* tcc does it in one go */
        execv("/bin/tcc", argv);
        printf("Can't find /bin/tcc\n");
        return 1;
    }
    for (i = 1; i < argc; i++) {
        p = argv[i];
        if (!strcmp(p, "-c")) c = 1;
        else if (*p == '-' && p[1] != 'l' && p[1] != 'L') fl[nf++] = p;
    }
    for (i = 1; i < argc; i++) {
        p = argv[i], k = strlen(p);
        if (*p == '-') { if (p[1] == 'l' || p[1] == 'L') ll[nl++] = p; continue; }
        if (k < 3 || strcmp(p + k - 2, ".c")) { ll[nl++] = p; continue; }
        printf("%s:\n", p);
        fflush(stdout);
        t = strcpy(malloc(k + 1), p);
        t = lastname(t);
        t[strlen(t) - 1] = 'o';
        j = 0;
        av[j++] = "tcc", av[j++] = "-c", av[j++] = "-o", av[j++] = t, av[j++] = p;
        for (k = 0; k < nf; k++) av[j++] = fl[k];
        av[j] = 0;
        if (call("/bin/tcc", av)) bad = 1;
        ll[nl++] = t;
    }
    if (bad || c) return bad;
    j = 0, av[j++] = "tcc";
    for (k = 0; k < nl; k++) av[j++] = ll[k];
    av[j] = 0;
    return call("/bin/tcc", av) != 0;
}
