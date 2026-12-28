/* write -- write to another user */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    struct { char name[8]; char tty, pad; short p2; unsigned time; } u;
    char t[] = "/dev/ttyx", me[9] = "???", b[512];
    int f, n, to = 0, my = ttyn(0);
    if (argc < 2) { say("Arg count\n"); return 1; }
    if ((f = open("/tmp/utmp", 0)) < 0) { say("cannot open utmp\n"); return 1; }
    while (read(f, &u, 16) == 16) {
        if (!u.name[0]) continue;
        if (u.tty == my) memcpy(me, u.name, 8);
        if (!strncmp(u.name, argv[1], 8) && !to) to = u.tty;
    }
    close(f);
    for (n = 7; n > 0 && (me[n] == ' ' || !me[n]); n--) me[n] = 0;
    if (!to) { say(argv[1]); say(" not logged in.\n"); return 1; }
    t[8] = to;
    if ((f = open(t, 1)) < 0) { say("Permission denied.\n"); return 1; }
    n = sprintf(b, "Message from %s tty%c...\n", me, my);
    write(f, b, n);
    while ((n = read(0, b, sizeof b)) > 0) {
        if (b[0] == '!') {
            char *av[4]; static char nm[] = "/tmp/wrshx";
            b[n - 1] = 0;
            av[0] = "sh", av[1] = nm, av[2] = 0;
            av[1][8] = my;
            if ((n = creat(av[1], 017)) >= 0) {
                write(n, b + 1, strlen(b + 1)), write(n, "\n", 1), close(n);
                call("/bin/sh", av);
                unlink(av[1]);
            }
            say("!\n");
            continue;
        }
        write(f, b, n);
    }
    write(f, "EOT\n", 4);
    return 0;
}
