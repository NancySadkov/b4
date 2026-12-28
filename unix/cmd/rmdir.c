/* rmdir -- remove empty directories; set-uid */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

static int rmd(char *d)
{
    struct { unsigned short i; char n[8]; } e;
    struct stat s, me;
    char p[300], q[300];
    int f, u = getuid();
    char *l = lastname(d);
    if (stat(d, &s) < 0) { printf("%s ?\n", d); return 1; }
    if (!(s.st_mode & S_DIR)) { printf("%s not a directory\n", d); return 1; }
    if (!*l || !strcmp(l, ".") || !strcmp(l, "..")) { printf("%s: cannot\n", d); return 1; }
    strncpy(q, d, 299), q[299] = 0, *lastname(q) = 0;
    if (!*q) strcpy(q, ".");
    if (stat(q, &me) < 0 || u && !((me.st_uid == u ? me.st_mode >> 2 : me.st_mode) & 1)) {
        printf("%s: permission\n", d);
        return 1;
    }
    stat(".", &me);
    if (me.st_ino == s.st_ino && me.st_ctime == s.st_ctime && me.st_addr[0] == s.st_addr[0]) { printf("%s: in use\n", d); return 1; }
    if ((f = open(d, 0)) < 0) { printf("%s ?\n", d); return 1; }
    while (read(f, &e, 10) == 10)
        if (e.i && strncmp(e.n, ".", 8) && strncmp(e.n, "..", 8)) {
            printf("%s not empty\n", d);
            close(f);
            return 1;
        }
    close(f);
    if (unlink(pathcat(p, sizeof p, d, "..")) < 0 || unlink(pathcat(p, sizeof p, d, ".")) < 0
        || unlink(d) < 0) { printf("%s ?\n", d); return 1; }
    return 0;
}

int main(int argc, char **argv)
{
    int i, bad = 0;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc; i++)
        if (strlen(argv[i]) < 290) bad |= rmd(argv[i]);
    return bad;
}
