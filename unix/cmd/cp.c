/* cp -- cp file1 file2, or files to a directory */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

static int cp(char *a, char *b)
{
    struct stat s, t;
    char p[300];
    int f, g, r;
    if ((f = open(a, 0)) < 0) { printf("Can't open file: %s\n", a); return 1; }
    fstat(f, &s);
    if (s.st_mode & S_DIR) { printf("%s is a directory\n", a); close(f); return 1; }
    if (isdir(b) && !(b = pathcat(p, sizeof p, b, lastname(a)))) return 1;
    if (stat(b, &t) == 0 && t.st_ino == s.st_ino && s.st_ino > 40
        && t.st_mtime == s.st_mtime && t.st_addr[0] == s.st_addr[0] && s.st_addr[0]) {
        printf("%s and %s are one file\n", a, b);
        return 1;
    }
    if ((g = creat(b, s.st_mode & 077)) < 0) { printf("Can't create file: %s\n", b); close(f); return 1; }
    r = copyfd(f, g);
    if (r) printf("Copy error: %s\n", b);
    close(f), close(g);
    return r != 0;
}

int main(int argc, char **argv)
{
    int i, bad = 0;
    if (argc < 3) { printf("Arg count\n"); return 1; }
    if (argc > 3 && !isdir(argv[argc - 1])) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc - 1; i++) bad |= cp(argv[i], argv[argc - 1]);
    return bad;
}
