/* who -- who is on the system: who [accounting file] */
#include <stdio.h>
#include <time.h>
int main(int argc, char **argv)
{
    struct { char name[8]; char tty, pad; short p2; unsigned time; } u;
    FILE *f = fopen(argc > 1 ? argv[1] : "/tmp/utmp", "r");
    time_t t;
    if (!f) { printf("cannot open %s\n", argc > 1 ? argv[1] : "/tmp/utmp"); return 1; }
    while (fread(&u, 16, 1, f) == 1) {
        if (!u.name[0] && argc < 2) continue;
        t = u.time / 60;
        printf("%-8.8s tty%c %.12s\n", u.name, u.tty ? u.tty : '?', ctime(&t) + 4);
    }
    return 0;
}
