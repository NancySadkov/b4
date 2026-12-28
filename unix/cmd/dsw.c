/* dsw -- delete interactively: dsw [directory]
   y deletes the file, x ends, everything else keeps it */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    char b[10], nm[10], a[64];
    int f, n;
    if (argc > 1 && chdir(argv[1]) < 0 || (f = open(".", 0)) < 0) { say("?\n"); return 1; }
    while (read(f, b, 10) == 10) {
        memcpy(nm, b + 2, 8), nm[8] = 0;
        if (!*(unsigned short *)b || nm[0] == '.' || isdir(nm)) continue;
        say(nm), say(" ");
        if ((n = read(0, a, sizeof a)) <= 0 || a[0] == 'x') return 0;
        if (a[0] == 'y' && unlink(nm) < 0) say("?\n");
    }
    return 0;
}
