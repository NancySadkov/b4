#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

static char *field(char **p, char *to, int n)
{
    char *s = *p;
    while (*s && *s != ':' && *s != '\n') {
        if (n > 1) *to++ = *s, n--;
        s++;
    }
    *to = 0;
    if (*s == ':') s++;
    *p = s;
    return to;
}

struct pwd *getpwnam(const char *nm)
{
    static struct pwd p;
    char ln[256], num[10], *s;
    FILE *f = fopen("/etc/passwd", "r");
    if (!f) { say("Can't open password file\n"); return 0; }
    while (fgets(ln, sizeof ln, f)) {
        s = ln;
        field(&s, p.name, 33);
        field(&s, p.pw, 33);
        field(&s, num, 10);
        field(&s, p.dir, 65);
        field(&s, p.shell, 65);
        p.uid = atoi(num);
        if (*p.name && !strcmp(nm, p.name)) { fclose(f); return &p; }
    }
    fclose(f);
    return 0;
}
