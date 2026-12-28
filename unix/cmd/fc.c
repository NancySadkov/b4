/* fc -- fortran command: fc [-c] name.f ... name.o ... [-lx]
   /usr/fort/fc1 turns fortran into C, tcc does the rest; library libf */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char **ll = calloc(argc + 8, sizeof *ll), *av[10], *t;
    int i, j, k, nl = 0, nf = 0, c = 0, bad = 0;
    static char tmp[] = "f.tmp1.c";
    if (argc < 2) { printf("Arg count\n"); return 1; }
    ll[nl++] = "tcc";
    for (i = 1; i < argc; i++) {
        k = strlen(argv[i]);
        if (!strcmp(argv[i], "-c")) { c = 1; continue; }
        if (k < 3 || strcmp(argv[i] + k - 2, ".f")) { ll[nl++] = argv[i]; continue; }
        printf("%s:\n", argv[i]);
        fflush(stdout);
        nf++;
        t = lastname(strcpy(malloc(k + 1), argv[i]));
        t[strlen(t) - 1] = 'o';
        av[0] = "fc1", av[1] = argv[i], av[2] = tmp, av[3] = 0;
        j = call("/usr/fort/fc1", av);
        if (!j) {
            av[0] = "tcc", av[1] = "-w", av[2] = "-fcommon", av[3] = "-c", av[4] = "-o", av[5] = t, av[6] = tmp, av[7] = 0;
            j = call("/bin/tcc", av);
        }
        unlink(tmp);
        if (j) bad = 1;
        ll[nl++] = t;
    }
    if (bad || c || nl == 1) return bad;
    ll[nl++] = "-lf", ll[nl] = 0;
    i = call("/bin/tcc", ll) != 0;
    if (nf == 1 && nl == 3) unlink(ll[1]);
    return i;
}
