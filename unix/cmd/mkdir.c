/* mkdir -- make directories; set-uid, since only the super-user may */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "cmd.h"

static int mk(char *d)
{
    char up[300], p[300], *l;
    struct stat s;
    int u = getuid(), i = strlen(d);
    while (i > 1 && d[i - 1] == '/') d[--i] = 0;
    l = lastname(d);
    memcpy(up, d, l - d), up[l - d] = 0;
    if (!*up) strcpy(up, ".");
    if (!*l || stat(up, &s) < 0 || !(s.st_mode & S_DIR)
        || u && !((s.st_uid == u ? s.st_mode >> 2 : s.st_mode) & 1)
        || makdir(d, 016) < 0) { printf("%s ?\n", d); return 1; }
    if (link(up, pathcat(p, sizeof p, d, "..")) < 0
        || link(d, pathcat(p, sizeof p, d, ".")) < 0) { printf("%s: links ?\n", d); return 1; }
    chown(d, u);
    return 0;
}

int main(int argc, char **argv)
{
    int i, bad = 0;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc; i++)
        if (strlen(argv[i]) < 290) bad |= mk(argv[i]); else bad = 1;
    return bad;
}
