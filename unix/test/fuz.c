#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static unsigned sd = 1;
static unsigned rn(void) { sd = sd * 1103515245 + 12345; return sd >> 8; }
extern int fsys(int a, int b, int c, int n);
asm("fsys:: 0 .ent ? 24 + .ldw .sys .gcf ! @");
char *nm[] = { "/", "a", "b", "d", "d/e", "/dev/mem", "/etc/motd", "..", ".", "/bin/sh", "", "/tmp/q", "/dev/ppt", "/dev/rk0" };
char buf[4096];
int val(void)
{
    switch (rn() % 8) {
    case 0: return rn() % 12;
    case 1: case 2: return (int)nm[rn() % 14];
    case 3: case 4: return (int)buf + rn() % 4096;
    case 5: return rn() % 600;
    case 6: return rn() << 8 ^ rn();
    default: return -(int)(rn() % 5);
    }
}
int main(int c, char **v)
{
    if (getuid() == 0) nm[5] = "f", nm[7] = "g", nm[13] = "h", nm[2]="i", nm[9]="j";
    int i, n, st, seeds = atoi(v[1]), from = c > 2 ? atoi(v[2]) : 1;
    for (i = from; i < from + seeds; i++) {
        if (fork() == 0) {
            sd = i; close(0); close(1); close(2);
            for (n = 0; n < 300; n++) {
                int k = rn() % 40;
                if (k == 1 || k == 2 || k == 7 || k == 11 || k == 21 || k == 22 || k == 25 || k == 3 && rn() % 4) continue; /* exit fork wait gtty.. */
                fsys(val(), val(), val(), k);
            }
            exit(0);
        }
        wait(&st);
    }
    printf("fuzz done\n");
    return 0;
}
