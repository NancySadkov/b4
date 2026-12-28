/* rew -- rew [0-7]: rewind a tape */
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char t[] = "/dev/tap0", b[512];
    int f;
    if (argc > 1) t[8] = argv[1][0];
    if (t[8] < '0' || t[8] > '7' || (f = open(t, 0)) < 0 || read(f, b, 512) != 512) { say("?\n"); return 1; }
    return 0;
}
