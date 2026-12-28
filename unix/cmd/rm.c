/* rm -- remove names of files */
#include <stdio.h>
#include <unistd.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int i, bad = 0;
    for (i = 1; i < argc; i++) {
        if (isdir(argv[i])) printf("%s: directory\n", argv[i]), bad = 1;
        else if (unlink(argv[i]) < 0) printf("%s ?\n", argv[i]), bad = 1;
    }
    return bad;
}
