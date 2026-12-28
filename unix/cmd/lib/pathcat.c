#include <string.h>
#include "cmd.h"

char *pathcat(char *to, int n, const char *d, const char *s)
{
    int l = strlen(d);
    if (l + strlen(s) + 2 > n) return 0;
    if (to != d) strcpy(to, d);
    if (l && to[l - 1] != '/') to[l++] = '/';
    strcpy(to + l, s);
    return to;
}
