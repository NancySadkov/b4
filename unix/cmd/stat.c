/* stat -- everything about files */
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    struct stat s;
    time_t t;
    char *u;
    int i, m, bad = 0;
    if (argc < 2) { printf("Arg count\n"); return 1; }
    for (i = 1; i < argc; i++) {
        if (stat(argv[i], &s) < 0) { printf("%s ?\n", argv[i]); bad = 1; continue; }
        m = s.st_mode;
        printf("%s: i %d ", argv[i], s.st_ino);
        putchar(m & S_DIR ? 'd' : m & S_LARGE ? 'l' : 's');
        putchar(m & S_SUID ? 'u' : m & S_EXEC ? 'x' : '-');
        putchar(m & S_UREAD ? 'r' : '-'), putchar(m & S_UWRITE ? 'w' : '-');
        putchar(m & S_OREAD ? 'r' : '-'), putchar(m & S_OWRITE ? 'w' : '-');
        u = uidname(s.st_uid);
        printf(" links %d owner %d", s.st_nlink, s.st_uid);
        if (u) printf(" (%s)", u);
        printf(" size %d\n", st_length(&s));
        t = s.st_ctime / 60, printf("  created  %s\n", ctime(&t));
        t = s.st_mtime / 60, printf("  modified %s\n", ctime(&t));
    }
    return bad;
}
