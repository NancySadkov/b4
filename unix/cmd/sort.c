/* sort -- sort [input [output]] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmd.h"
static int cmp(const void *a, const void *b)
{
    const unsigned char *x = *(unsigned char **)a, *y = *(unsigned char **)b;
    while (*x == *y && *x != '\n') x++, y++;
    return (*x == '\n' ? -1 : *x) - (*y == '\n' ? -1 : *y);
}
int main(int argc, char **argv)
{
    int len, n = 0, i;
    unsigned char *b, *p, **l;
    FILE *f = stdout;
    char *in = argc > 1 ? argv[1] : 0;
    if (argc > 3) { printf("Arg count\n"); return 1; }
    if (!in || !strcmp(in, "-")) {
        int m = 65536;
        b = malloc(m + 2);
        for (len = 0; b && (i = getchar()) >= 0; b[len++] = i)
            if (len == m && !(b = realloc(b, (m *= 2) + 2))) break;
    } else if (!(b = readfile(in, &len))) { printf("%s: cannot open\n", in); return 1; }
    if (!b) { printf("no memory\n"); return 1; }
    if (len && b[len - 1] != '\n') b = realloc(b, len + 2), b[len++] = '\n';
    for (i = 0; i < len; i++) n += b[i] == '\n';
    if (!(l = malloc((n + 1) * sizeof *l))) { printf("no memory\n"); return 1; }
    for (n = 0, p = b; p < b + len; p++) { l[n++] = p; while (*p != '\n') p++; }
    qsort(l, n, sizeof *l, cmp);
    if (argc > 2 && !(f = fopen(argv[2], "w"))) { printf("%s: cannot create\n", argv[2]); return 1; }
    for (i = 0; i < n; i++) for (p = l[i]; ; p++) { putc(*p, f); if (*p == '\n') break; }
    if (fflush(f) || ferror(f)) { printf("write error\n"); return 1; }
    return 0;
}
