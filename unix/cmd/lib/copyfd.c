#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

int copyfd(int from, int to)
{
    static char b[4096];
    int n;
    while ((n = read(from, b, sizeof b)) > 0)
        if (write(to, b, n) != n) return -1;
    return n;
}
