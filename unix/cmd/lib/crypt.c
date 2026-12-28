#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

/* scramble a password; eight characters come out */
char *crypt(const char *s)
{
    static char r[9];
    unsigned h = 2166136261u, k = 0;
    int i;
    if (!*s) { r[0] = 0; return r; }
    for (i = 0; i < 1000; i++) {
        const char *p;
        for (p = s; *p; p++) h = (h ^ *p) * 16777619u, k = (k << 7 | k >> 25) ^ h;
        h ^= k >> 3;
    }
    for (i = 0; i < 8; i++) {
        int c = i < 4 ? h >> 6 * i & 63 : k >> 6 * (i - 4) & 63;
        r[i] = c < 26 ? 'a' + c : c < 52 ? 'A' + c - 26 : c < 62 ? '0' + c - 52 : c == 62 ? '.' : '/';
    }
    return r;
}
