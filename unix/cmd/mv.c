/* mv -- mv name1 name2, or files to a directory */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include "cmd.h"

static int mv(char *a, char *b)
{
    struct stat s, t;
    char p[300];
    int f, g;
    if (stat(a, &s) < 0) { printf("%s: no such file\n", a); return 1; }
    if (isdir(b) && !(b = pathcat(p, sizeof p, b, lastname(a)))) return 1;
    if (stat(b, &t) == 0) {
        if (!strcmp(a, b)) { printf("%s: same name\n", a); return 1; }
        if (t.st_mode & S_DIR) { printf("%s is a directory\n", b); return 1; }
        if (unlink(b) < 0) { printf("%s: cannot remove\n", b); return 1; }
        /* two links to one file: one of them is gone now */
        if (stat(a, &t) < 0) return 0;
    }
    if (s.st_mode & S_DIR) {
        /* only for the super-user, and within its directory */
        char *x = strrchr(a, '/'), *y = strrchr(b, '/');
        int n = x ? x - a : 0, m = y ? y - b : 0;
        if (n != m || strncmp(a, b, n)) { printf("%s is a directory\n", a); return 1; }
    }
    if (link(a, b) < 0) {
        if (errno != EXDEV || s.st_mode & S_DIR) { printf("%s: cannot move to %s\n", a, b); return 1; }
        /* another file system: copy */
        if ((f = open(a, 0)) < 0 || (g = creat(b, s.st_mode & 077)) < 0) { printf("%s: cannot copy\n", a); return 1; }
        if (copyfd(f, g)) { printf("Copy error: %s\n", b); unlink(b); return 1; }
        close(f), close(g);
        chown(b, s.st_uid);
        mdate(b, s.st_mtime);
    }
    if (unlink(a) < 0) { printf("%s: cannot unlink\n", a); return 1; }
    return 0;
}

int main(int argc, char **argv)
{
    int i, bad = 0;
    if (argc < 3 || argc > 3 && !isdir(argv[argc - 1])) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc - 1; i++) bad |= mv(argv[i], argv[argc - 1]);
    return bad;
}
