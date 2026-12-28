/* du -- disk usage: du [-s] [-a] [name ...] */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"
static int sf, af;
static unsigned char seen[2][8192];
static int blocks(struct stat *s)
{
    int k = (st_length(s) + 511) / 512;
    return s->st_mode & S_LARGE ? k + (k + 255) / 256 : k;
}
static int du(char *d, int depth)
{
    struct stat s;
    char b[10], nm[9], p[300];
    int f, sum;
    if (stat(d, &s) < 0) { printf("%s ?\n", d); return 0; }
    sum = blocks(&s);
    if (!(s.st_mode & S_DIR)) {
        /* a file with several names counts once */
        if (s.st_nlink > 1) {
            int w = !strncmp(d, "/usr/", 5);
            if (seen[w][s.st_ino >> 3] >> (s.st_ino & 7) & 1) return 0;
            seen[w][s.st_ino >> 3] |= 1 << (s.st_ino & 7);
        }
        if (af || !depth) printf("%5d %s\n", sum, d);
        return sum;
    }
    if (depth < 9 && (f = open(d, 0)) >= 0) {
        while (read(f, b, 10) == 10) {
            memcpy(nm, b + 2, 8), nm[8] = 0;
            if (!*(unsigned short *)b || !strcmp(nm, ".") || !strcmp(nm, "..")) continue;
            if (pathcat(p, sizeof p, d, nm)) sum += du(p, depth + 1);
        }
        close(f);
    }
    if (!sf || !depth) printf("%5d %s\n", sum, d);
    return sum;
}
int main(int argc, char **argv)
{
    char *p;
    for (; argc > 1 && argv[1][0] == '-'; argc--, argv++)
        for (p = argv[1] + 1; *p; p++) if (*p == 's') sf = 1; else if (*p == 'a') af = 1;
    if (argc < 2) du(".", 0);
    for (; argc > 1; argc--, argv++) du(argv[1], 0);
    return 0;
}
