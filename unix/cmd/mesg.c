/* mesg -- mesg [n] [y]: may others write on this typewriter */
#include <unistd.h>
#include <string.h>
#include <sys/stat.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char t[] = "/dev/ttyx";
    struct stat s;
    int m;
    t[8] = ttyn(0);
    if (t[8] == 'x' || stat(t, &s) < 0) { say("?\n"); return 1; }
    m = s.st_mode & 0377;
    if (argc > 1 && argv[1][0] == 'n') m &= ~1;
    else if (argc > 1 && argv[1][0] == 'y') m |= 1;
    else if (argc > 1) { say("?\n"); return 1; }
    else m ^= 1;
    if (chmod(t, m) < 0) { say("?\n"); return 1; }
    say(s.st_mode & 1 ? "was y\n" : "was n\n");
    return 0;
}
