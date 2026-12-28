/* cat -- join files; - is the standard input */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int i, f, bad = 0;
    if (argc < 2) return copyfd(0, 1) != 0;
    for (i = 1; i < argc; i++) {
        f = strcmp(argv[i], "-") ? open(argv[i], 0) : 0;
        if (f < 0) { say(argv[i]); say(" ?\n"); bad = 1; continue; }
        if (copyfd(f, 1)) bad = 1;
        if (f) close(f);
    }
    return bad;
}
