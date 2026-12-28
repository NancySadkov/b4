/* ds -- walk the directory hierarchy and compare the links found with the
   counts in the i-nodes: ds [file system directory] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"
static unsigned char cnt[8192], lnk[8192];
static char *nm[8192];
static int bad, nf, nd;

static void walk(char *d, int up, int depth)
{
    unsigned char e[10];
    char p[300], n[9];
    struct stat s, t;
    int f = open(d, 0), i, dot = 0, dd = 0;
    if (f < 0 || stat(d, &s) < 0) { printf("%s unreadable\n", d), bad = 1; return; }
    nd++;
    while (read(f, e, 10) == 10) {
        if (!(i = e[0] | e[1] << 8)) continue;
        memcpy(n, e + 2, 8), n[8] = 0;
        if (i < 8192) cnt[i]++;
        if (!strcmp(n, ".")) { if (i != s.st_ino) printf("**** %s/. is %d\n", d, i), bad = 1; dot = 1; continue; }
        if (!strcmp(n, "..")) { if (up && i != up) printf("**** %s/.. is %d\n", d, i), bad = 1; dd = 1; continue; }
        if (!pathcat(p, sizeof p, d, n)) continue;
        if (stat(p, &t) < 0) { printf("**** %s: no i-node %d\n", p, i), bad = 1; continue; }
        if (t.st_ino != i) { if (i < 8192) cnt[i]--, lnk[i] = 0; continue; }  /* mounted on */
        if (i < 8192) {
            lnk[i] = t.st_nlink;
            if (!nm[i] && (nm[i] = malloc(strlen(p) + 1))) strcpy(nm[i], p);
        }
        if (t.st_mode & S_DIR) { if (depth < 9) walk(p, s.st_ino, depth + 1); } else nf++;
    }
    if (!dot || !dd) printf("**** %s: no . or ..\n", d), bad = 1;
    close(f);
}
int main(int argc, char **argv)
{
    int i;
    walk(argc > 1 ? argv[1] : "/", 0, 0);
    for (i = 41; i < 8192; i++)
        if (lnk[i] && cnt[i] != lnk[i]) printf("**** %s: %d links, i-node %d has %d\n", nm[i] ? nm[i] : "?", cnt[i], i, lnk[i]), bad = 1;
    printf("%d directories, %d files\n", nd, nf);
    return bad;
}
