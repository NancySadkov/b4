#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

int call(char *file, char **av)
{
    int p, q, st = 0;
    if ((p = fork()) < 0) { say("Try again\n"); return -1; }
    if (!p) { execv(file, av); say("Can't find "); say(file); say("\n"); _exit(127); }
    while ((q = wait(&st)) != p) if (q < 0) return -1;
    return st;
}
