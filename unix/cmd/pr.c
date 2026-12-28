/* pr -- print files with headings: pr [-lcm] file ...
   -l 78 lines to a page, -c the present date, -m that of the file */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
int main(int argc, char **argv)
{
    int i, len = 66, now = 0, c, line, page, bad = 0, n;
    char *p, d[32];
    struct stat s;
    time_t t;
    FILE *f;
    for (; argc > 1 && argv[1][0] == '-' && argv[1][1]; argc--, argv++)
        for (p = argv[1] + 1; *p; p++) if (*p == 'l') len = 78; else if (*p == 'c') now = 1; else if (*p == 'm') now = 0;
    for (i = argc > 1 ? 1 : 0; i < argc; i++) {
        f = i ? fopen(argv[i], "r") : stdin;
        if (!f) { printf("%s ?\n", argv[i]); bad = 1; continue; }
        time(&t);
        if (!now && i && stat(argv[i], &s) == 0) t = s.st_mtime / 60;
        strcpy(d, ctime(&t)), d[16] = 0;
        c = getc(f);
        for (page = 1; c >= 0; page++) {
            printf("\n\n%s  %s  Page %d\n\n\n", d, i ? argv[i] : "", page);
            for (line = 5; line < len - 5 && c >= 0; line++) {
                for (n = 0; c >= 0 && c != '\n' && c != '\f'; c = getc(f)) putchar(c), n++;
                putchar('\n');
                if (c == '\f') { c = getc(f); if (c == '\n') c = getc(f); line++; break; }
                if (c == '\n') c = getc(f);
            }
            for (; line < len; line++) putchar('\n');
        }
        if (i) fclose(f);
    }
    return bad;
}
