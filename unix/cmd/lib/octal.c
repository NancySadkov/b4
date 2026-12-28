#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

int octal(const char *s)
{
    int n = 0;
    if (!*s) return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '7') return -1;
        n = n * 8 + *s - '0';
    }
    return n;
}

char *lastname(char *s)
{
    char *p = strrchr(s, '/');
    return p ? p + 1 : s;
}
