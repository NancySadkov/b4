/* chball -- chball e|c: which ball the 2741 typewriter has */
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int m[3];
    if (argc != 2 || gtty(0, m) < 0) { say("?\n"); return 1; }
    if (argv[1][0] == 'e') m[2] &= ~02000;
    else if (argv[1][0] == 'c') m[2] |= 02000;
    else { say("?\n"); return 1; }
    return stty(0, m) < 0;
}
