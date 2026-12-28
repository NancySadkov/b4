/* stty -- set the modes of the typewriter: [-]echo tabs lcase nl raw */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sgtty.h>
static struct { char *n; int set, clr; } tab[] = {
    {"echo", ECHO, 0}, {"-echo", 0, ECHO}, {"tabs", 0, XTABS}, {"-tabs", XTABS, 0},
    {"lcase", LCASE, 0}, {"-lcase", 0, LCASE}, {"nl", 0, CRMOD}, {"-nl", CRMOD, 0},
    {"raw", RAW, 0}, {"-raw", 0, RAW}, {0}
};
int main(int argc, char **argv)
{
    int m[3], i, j;
    if (gtty(0, m) < 0) { printf("not a typewriter\n"); return 1; }
    if (argc < 2) {
        printf("%secho %stabs %slcase %snl %sraw\n", m[2] & ECHO ? "" : "-", m[2] & XTABS ? "-" : "",
            m[2] & LCASE ? "" : "-", m[2] & CRMOD ? "-" : "", m[2] & RAW ? "" : "-");
        return 0;
    }
    for (i = 1; i < argc; i++) {
        for (j = 0; tab[j].n && strcmp(tab[j].n, argv[i]); j++) ;
        if (!tab[j].n) { printf("Bad option %s\n", argv[i]); return 1; }
        m[2] = m[2] & ~tab[j].clr | tab[j].set;
    }
    return stty(0, m) < 0;
}
