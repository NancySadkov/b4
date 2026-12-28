/* mail -- mail                 type the mailbox, then ask about it
          mail letter user ...  send a letter; - is the typewriter
          mail user ...         the same, if there is no such file; set-uid */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"

static char me[17];

static int send(char *text, int n, char *to)
{
    struct pwd *p = getpwnam(to);
    char box[100], h[100];
    struct stat s;
    time_t t;
    int f, k;
    if (!p) { printf("%s ?\n", to); return 1; }
    if (!pathcat(box, sizeof box, p->dir, "mailbox")) return 1;
    if (stat(box, &s) < 0) {
        if ((f = creat(box, 014)) < 0) { printf("cannot write to %s\n", to); return 1; }
        chown(box, p->uid);
    } else if ((f = open(box, 1)) < 0) { printf("cannot write to %s\n", to); return 1; }
    lseek(f, 0, 2);
    time(&t);
    k = sprintf(h, "From %s %s\n", me, ctime(&t));
    write(f, h, k);
    k = write(f, text, n);
    write(f, "\n", 1);
    close(f);
    if (k != n) { printf("write error\n"); return 1; }
    return 0;
}

int main(int argc, char **argv)
{
    int u = getuid(), f, i, n = 0, m = 4096, bad = 0;
    char *nm = uidname(u), *b, a[32];
    if (nm) strcpy(me, nm); else sprintf(me, "%d", u);
    if (argc < 2) {
        setuid(u);
        if ((f = open("mailbox", 0)) < 0) { say("No mail.\n"); return 0; }
        if ((i = read(f, a, 1)) < 1) { say("No mail.\n"); return 0; }
        lseek(f, 0, 0);
        copyfd(f, 1);
        close(f);
        if (!isatty(0)) return 0;
        say("Save? ");
        if (read(0, a, sizeof a) > 0 && a[0] == 'y') {
            int g = open("mbox", 1);
            if (g < 0) g = creat("mbox", 014);
            if (g < 0 || (f = open("mailbox", 0)) < 0) { say("cannot save\n"); return 1; }
            lseek(g, 0, 2);
            if (copyfd(f, g)) { say("cannot save\n"); return 1; }
        }
        close(creat("mailbox", 014));
        return 0;
    }
    i = 2;
    if (!strcmp(argv[1], "-")) f = 0;
    else if (getpwnam(argv[1])) f = 0, i = 1;
    else {
        struct stat s;
        /* the letter must be one its sender may read */
        if (stat(argv[1], &s) < 0 || u && !((s.st_uid == u ? s.st_mode >> 2 : s.st_mode) & 2)
            || (f = open(argv[1], 0)) < 0) { printf("%s ?\n", argv[1]); return 1; }
    }
    if (i >= argc) { say("Arg count\n"); return 1; }
    b = malloc(m);
    for (;;) {
        int k;
        if (n + 512 > m) b = realloc(b, m *= 2);
        if (!b) { say("no memory\n"); return 1; }
        if ((k = read(f, b + n, 512)) <= 0) break;
        n += k;
    }
    for (; i < argc; i++) bad |= send(b, n, argv[i]);
    return bad;
}
