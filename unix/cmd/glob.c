/* glob -- /etc/glob command args: * ? [ ] in the arguments become the
   names of files that match; a quoted one has the 0200 bit */
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include "cmd.h"

#define NAV 1500
#define NSTR 30000
static char *av[NAV + 4], str[NSTR], *sp = str;
static int n = 1, ncoll;

static int amatch(char *s, char *p)
{
    int c, sc, ok, lc;
    for (;; s++) {
        sc = *s, c = *p++ & 0377;
        switch (c) {
        case 0:
            return !sc;
        case '*':
            while (*p == '*') p++;
            do if (amatch(s, p)) return 1;
            while (*s++);
            return 0;
        case '?':
            if (!sc) return 0;
            break;
        case '[':
            if (!sc) return 0;
            for (ok = 0, lc = 0; (c = *p++ & 0177) != ']'; lc = c) {
                if (!c) return 0;
                if (c == '-' && lc && *p && *p != ']') {
                    c = *p++ & 0177;
                    if (lc <= sc && sc <= c) ok = 1;
                } else if (c == sc) ok = 1;
            }
            if (!ok) return 0;
            break;
        default:
            if ((c & 0177) != sc) return 0;
        }
    }
}

static char *put(char *a, char *b)
{
    char *s = sp;
    int l = strlen(a) + strlen(b) + 1;
    if (n >= NAV || sp + l > str + NSTR) {
        say("Arg list too long\n");
        exit(1);
    }
    strcpy(sp, a), strcat(sp, b);
    sp += l;
    return s;
}

static int special(char *s)
{
    for (; *s; s++) if (*s == '*' || *s == '?' || *s == '[') return 1;
    return 0;
}

static int cmp(const void *a, const void *b) { return strcmp(*(char **)a, *(char **)b); }

static void strip(char *s) { for (; *s; s++) *s &= 0177; }

/* the names in directory `pre' that match the pattern p (up to a /) */
static void expand(char *pre, char *p)
{
    struct { unsigned short ino; char name[8]; } e;
    char pat[256], nm[12], path[512], *q = p;
    int f, k = 0;
    while (*q && *q != '/' && k < 255) pat[k++] = *q++;
    pat[k] = 0;
    if ((f = open(*pre ? pre : ".", 0)) < 0) {
        if (!ncoll) { say("No directory\n"); exit(1); }
        return;
    }
    while (read(f, &e, 10) == 10) {
        if (!e.ino) continue;
        memcpy(nm, e.name, 8), nm[8] = 0;
        if (nm[0] == '.' && pat[0] != '.') continue;
        if (!amatch(nm, pat)) continue;
        if (strlen(pre) + 12 + strlen(q) > sizeof path) continue;
        strcpy(path, pre), strcat(path, nm);
        if (!*q) { av[n++] = put(path, ""), ncoll++; continue; }
        strcat(path, "/");
        for (k = 1; q[k] == '/'; k++) ;
        if (special(q + k)) {
            int g = open(path, 0);
            if (g >= 0) {               /* a directory begins with .. */
                k = read(g, path + 400, 10) == 10;
                close(g);
                if (k && path[402] == '.') {
                    char *r = q + 1;
                    char dir[400];
                    strcpy(dir, path);
                    while (*r == '/') r++;
                    while (*r && strchr(r, '/')) {
                        /* parts without a pattern go along */
                        char *t = strchr(r, '/'), sv = *t;
                        *t = 0;
                        k = special(r);
                        *t = sv;
                        if (k) break;
                        strncat(dir, r, t + 1 - r);
                        r = t + 1;
                    }
                    expand(dir, r);
                }
            }
        } else {
            strcat(path, q + k);
            strip(path);
            if ((k = open(path, 0)) >= 0) close(k), av[n++] = put(path, ""), ncoll++;
        }
    }
    close(f);
}

int main(int argc, char **argv)
{
    int i, first;
    char *p, *s, pre[256], bin[300];

    if (argc < 2) { say("Arg count\n"); return 1; }
    av[n++] = argv[1];
    strip(argv[1]);
    for (i = 2; i < argc; i++) {
        p = argv[i];
        if (!special(p)) {
            strip(p);
            av[n++] = put(p, "");
            continue;
        }
        /* split off the directories before the first pattern */
        for (s = p; ; s = strchr(s, '/') + 1) {
            char *t = strchr(s, '/');
            int k;
            if (!t) break;
            *t = 0, k = special(s), *t = '/';
            if (k) break;
        }
        if (s - p > 255) continue;
        memcpy(pre, p, s - p), pre[s - p] = 0;
        strip(pre);
        first = n, ncoll = 0;
        ncoll = 0;
        expand(pre, s);
        qsort(av + first, n - first, sizeof *av, cmp);
        if (first == n) {
            say("No match\n");
            return 1;
        }
    }
    av[n] = 0;
    execv(av[1], av + 1);
    strcpy(bin, "/bin/");
    strncat(bin, av[1], 250);
    execv(bin, av + 1);
    strcpy(bin, "/usr/bin/");
    strncat(bin, av[1], 250);
    execv(bin, av + 1);
    if ((i = open(bin, 0)) < 0)
        strcpy(bin, "/bin/"), strncat(bin, av[1], 250), i = open(bin, 0);
    if (i >= 0) {
        close(i);
        av[0] = "/bin/sh", av[1] = bin;
        execv("/bin/sh", av);
    }
    say("No command\n");
    return 1;
}
