/* od -- dump: od [-abcdhow] [file] [[+]offset[.][b]] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static void ch(int c)
{
    char *e = c == 0 ? "\\0" : c == '\b' ? "\\b" : c == '\t' ? "\\t" : c == '\n' ? "\\n"
            : c == '\f' ? "\\f" : c == '\r' ? "\\r" : 0;
    if (e) printf("  %s", e);
    else if (c >= ' ' && c < 0177) printf("   %c", c);
    else printf(" %03o", c);
}
int main(int argc, char **argv)
{
    static unsigned char b[16], old[16];
    char *fmt = "o", *p;
    FILE *f = stdin;
    int n, i, off = 0, same = 0, first = 1, base = 8, star = 0;
    if (argc > 1 && argv[1][0] == '-') fmt = argv[1] + 1, argc--, argv++;
    if (argc > 1 && argv[1][0] != '+') {
        if (!(f = fopen(argv[1], "r"))) { printf("cannot open %s\n", argv[1]); return 1; }
        argc--, argv++;
    }
    if (argc > 1) {
        p = argv[1] + (argv[1][0] == '+');
        n = strlen(p);
        if (strchr(p, '.')) base = 10;
        off = strtol(p, 0, base);
        if (n && p[n - 1] == 'b') off *= 512;
        if (fseek(f, off, 0) < 0) for (i = 0; i < off && getc(f) >= 0; i++) ;
    }
    while ((n = fread(b, 1, 16, f)) > 0) {
        same = !first && n == 16 && !memcmp(b, old, 16);
        if (same) { if (!star) printf("*\n"); star = 1; }
        else {
            star = 0;
            for (i = n; i < 16; i++) b[i] = 0;
            for (p = fmt; *p; p++) {
                if (p == fmt) printf("%07o", off); else printf("       ");
                for (i = 0; i < n; i += *p == 'b' || *p == 'c' || *p == 'a' ? 1 : *p == 'w' ? 4 : 2) {
                    int w = b[i] | b[i + 1] << 8;
                    switch (*p) {
                    case 'b': printf(" %03o", b[i]); break;
                    case 'a': case 'c': ch(b[i]); break;
                    case 'd': printf("  %05d", w); break;
                    case 'h': case 'x': printf("    %04x", w); break;
                    case 'w': printf("        %08x", *(unsigned *)(b + i)); break;
                    default: printf("  %06o", w);
                    }
                }
                printf("\n");
            }
        }
        memcpy(old, b, 16);
        first = 0;
        off += n;
    }
    printf("%07o\n", off);
    return 0;
}
