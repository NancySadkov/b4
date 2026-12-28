/* chmod -- chmod octal file ... */
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int i, m, bad = 0;
    if (argc < 3 || (m = octal(argv[1])) < 0) { say("?\n"); return 1; }
    for (i = 2; i < argc; i++)
        if (chmod(argv[i], m) < 0) say(argv[i]), say(" ?\n"), bad = 1;
    return bad;
}
