/* skip -- skip n: pass over the next n lines of a command file */
#include <stdlib.h>
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int n, m[3];
    char c;
    if (argc < 2 || (n = atoi(argv[1])) < 0 || gtty(0, m) >= 0) { say("skip error\n"); return 1; }
    while (n > 0 && read(0, &c, 1) == 1) n -= c == '\n';
    return 0;
}
