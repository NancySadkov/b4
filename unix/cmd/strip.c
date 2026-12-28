/* strip -- remove the symbols from programs */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    int i, f, n, len, bad = 0;
    for (i = 1; i < argc; i++) {
        unsigned char *b = readfile(argv[i], &len);
        unsigned *h = (unsigned *)b;
        if (!b) { printf("open error: %s\n", argv[i]); bad = 1; continue; }
        if (len < 32 || h[0] != 0407 || h[1] > len || h[2] > len || (n = 32 + h[1] + h[2]) > len) {
            printf("improper format: %s\n", argv[i]);
            bad = 1;
            continue;
        }
        h[4] = 0;
        /* creat does not change the mode of a file that exists */
        if ((f = creat(argv[i], 037)) < 0 || write(f, b, n) != n) { printf("can't rewrite: %s\n", argv[i]); bad = 1; }
        close(f);
    }
    return bad;
}
