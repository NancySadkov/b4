/* tm -- where the time went, in all and since the last tm; or for a
   command: tm [command args] */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
struct t { unsigned tim, sys, wait, idl, usr, err; };
static int get(struct t *t)
{
    static unsigned char b[1024];
    int f = open("/dev/rf0", 0);
    if (f < 0 || read(f, b, 1024) != 1024) return -1;
    close(f);
    t->tim = *(unsigned *)(b + 1000), t->sys = *(unsigned *)(b + 1004), t->wait = *(unsigned *)(b + 1008);
    t->idl = *(unsigned *)(b + 1012), t->usr = *(unsigned *)(b + 1016), t->err = *(unsigned short *)(b + 1020);
    return 0;
}
static void pt(unsigned t)
{
    unsigned s = t / 60, h = s / 3600, m = s / 60 % 60;
    if (h) printf("%5u:%02u:%02u.%u", h, m, s % 60, t % 60 / 6);
    else if (m) printf("%8u:%02u.%u", m, s % 60, t % 60 / 6);
    else printf("%11u.%u", s, t % 60 / 6);
}
static void line(char *n, unsigned a, unsigned b) { printf("%s", n); pt(a); pt(a - b); printf("\n"); }
int main(int argc, char **argv)
{
    struct t o = {0}, n;
    int f;
    if ((f = open("/tmp/ttmp", 0)) >= 0) { if (read(f, &o, sizeof o) != sizeof o) o.tim = 0; close(f); }
    if (get(&n) < 0) { printf("cannot open super-block\n"); return 1; }
    if (argc > 1) { 
        char b[300];
        o = n;
        if ((f = fork()) == 0) {
            execv(argv[1], argv + 1);
            if (pathcat(b, sizeof b, "/bin", argv[1])) execv(b, argv + 1);
            if (pathcat(b, sizeof b, "/usr/bin", argv[1])) execv(b, argv + 1);
            say("no command\n");
            _exit(1);
        }
        while (f > 0 && wait(0) != f) ;
        get(&n);
    }
    if (o.tim > n.tim || !o.tim) o = n;
    line("tim", n.tim, o.tim);
    line("ovh", n.sys, o.sys);
    line("dsk", n.wait, o.wait);
    line("idl", n.idl, o.idl);
    line("usr", n.usr, o.usr);
    printf("der  %u, %u\n", n.err, n.err - o.err);
    if ((f = creat("/tmp/ttmp", 017)) < 0) { printf("cannot create time file\n"); return 1; }
    write(f, &n, sizeof n);
    return 0;
}
