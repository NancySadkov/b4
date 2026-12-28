/* chown -- chown owner file ... */
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int i, u, bad = 0;
    if (argc < 3) { say("?\n"); return 1; }
    if ((u = uidof(argv[1])) < 0) { say("Who?\n"); return 1; }
    for (i = 2; i < argc; i++)
        if (chown(argv[i], u) < 0) say(argv[i]), say(" ?\n"), bad = 1;
    return bad;
}
