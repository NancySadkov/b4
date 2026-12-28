#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

static int uids(const char *nm, int id, char *out)
{
    FILE *f = fopen("/etc/uids", "r");
    char ln[64], *p;
    if (!f) return -1;
    while (fgets(ln, sizeof ln, f)) {
        if (!(p = strchr(ln, ':'))) continue;
        *p++ = 0;
        if (nm ? !strcmp(ln, nm) : atoi(p) == id) {
            if (out) strncpy(out, ln, 16), out[16] = 0;
            fclose(f);
            return atoi(p);
        }
    }
    fclose(f);
    return -1;
}

int uidof(const char *s)
{
    char *e;
    int n = strtol(s, &e, 10);
    if (*s && !*e) return n;
    return uids(s, 0, 0);
}

char *uidname(int u)
{
    static char nm[17];
    return uids(0, u, nm) < 0 ? 0 : nm;
}
