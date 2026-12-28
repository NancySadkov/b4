/* ln -- ln name1 [name2] */
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char p[300], *b;
    if (argc < 2 || argc > 3) { say("Arg count\n"); return 1; }
    b = argc == 3 ? argv[2] : lastname(argv[1]);
    if (argc == 3 && isdir(b)) b = pathcat(p, sizeof p, b, lastname(argv[1]));
    if (!b || link(argv[1], b) < 0) { say("?\n"); return 1; }
    return 0;
}
