/* wc -- lines, words and characters */
#include <stdio.h>
#include <ctype.h>
int main(int argc, char **argv)
{
    int i, c, l, w, n, in, tl = 0, tw = 0, tn = 0, bad = 0;
    FILE *f;
    for (i = argc < 2 ? 0 : 1; i < argc; i++) {
        f = i ? fopen(argv[i], "r") : stdin;
        if (!f) { printf("%s: cannot open\n", argv[i]); bad = 1; continue; }
        for (l = w = n = in = 0; (c = getc(f)) >= 0; n++) {
            if (c == '\n') l++;
            if (isspace(c)) in = 0; else if (!in) in = 1, w++;
        }
        printf("%7d%7d%7d %s\n", l, w, n, i ? argv[i] : "");
        tl += l, tw += w, tn += n;
        if (i) fclose(f);
    }
    if (argc > 2) printf("%7d%7d%7d total\n", tl, tw, tn);
    return bad;
}
