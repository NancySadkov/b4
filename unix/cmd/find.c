/* find -- find files by name or (octal) i-number in all directories */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
static char **av;
static int n;
static void walk(char *d, int depth)
{
    struct { unsigned short i; char n[8]; } e[51];
    char p[300], nm[9];
    int f = open(d, 0), k, i, j;
    if (f < 0) return;
    while ((k = read(f, e, 510)) > 0)
        for (i = 0; i < k / 10; i++) {
            char *q = (char *)e + 10 * i;
            memcpy(nm, q + 2, 8), nm[8] = 0;
            if (!*(unsigned short *)q || !strcmp(nm, ".") || !strcmp(nm, "..")) continue;
            if (!pathcat(p, sizeof p, d, nm)) continue;
            for (j = 0; j < n; j++)
                if (!strncmp(av[j], nm, 8) || octal(av[j]) == *(unsigned short *)q) { printf("%s\n", p); break; }
            if (depth < 9 && isdir(p)) walk(p, depth + 1);
        }
    close(f);
}
int main(int argc, char **argv)
{
    if (argc < 2) { printf("Arg count\n"); return 1; }
    av = argv + 1, n = argc - 1;
    walk("/", 0);
    return 0;
}
