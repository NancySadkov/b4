/* cmp -- compare two files: offset and the two bytes, octal */
#include <stdio.h>
int main(int argc, char **argv)
{
    FILE *a, *b;
    int c, d, n, bad = 0;
    if (argc != 3) { printf("cmp: arg count\n"); return 2; }
    if (!(a = fopen(argv[1], "r")) || !(b = fopen(argv[2], "r"))) {
        printf("%s: cannot open\n", argv[1 + !!a]);
        return 2;
    }
    for (n = 0; ; n++) {
        c = getc(a), d = getc(b);
        if (c < 0 || d < 0) break;
        if (c != d) printf("%06o %03o %03o\n", n, c, d), bad = 1;
    }
    if (c != d) printf("EOF on %s\n", argv[c < 0 ? 1 : 2]), bad = 1;
    return bad;
}
