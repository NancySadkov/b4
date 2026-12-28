/* ls -- list files: ls [-ltasdu] name ... */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"

struct ent { char *name; int bad; struct stat st; };
static struct ent *tab;
static int n, max, lf, tf, af, sf, df, uf;

static void add(char *dir, char *nm)
{
    struct ent *e;
    char path[300];
    if (n == max && !(tab = realloc(tab, (max += 100) * sizeof *tab))) {
        say("no memory\n");
        exit(1);
    }
    e = &tab[n];
    e->name = strcpy(malloc(strlen(nm) + 1), nm);
    e->bad = 0;
    path[0] = 0;
    if (dir && strlen(dir) < 280) {
        strcpy(path, dir);
        if (*dir && dir[strlen(dir) - 1] != '/') strcat(path, "/");
    }
    if (strlen(nm) < 290 - strlen(path)) strcat(path, nm);
    if (lf || tf || sf || !dir)
        e->bad = stat(path, &e->st) < 0;
    if (e->bad && !dir) {
        printf("%s nonexistent\n", nm);
        return;
    }
    n++;
}

static int cmp(const void *a, const void *b)
{
    const struct ent *x = a, *y = b;
    if (tf && x->st.st_mtime != y->st.st_mtime)
        return x->st.st_mtime < y->st.st_mtime ? 1 : -1;
    return strcmp(x->name, y->name);
}

static int blocks(struct stat *s)
{
    int k = (st_length(s) + 511) / 512;
    if (s->st_mode & S_LARGE) k += (k + 255) / 256;
    return k;
}

static void list(int from, int total)
{
    int i, sum = 0;
    char *u;
    time_t t;
    qsort(tab + from, n - from, sizeof *tab, cmp);
    if ((lf || sf) && total) {
        for (i = from; i < n; i++) if (!tab[i].bad) sum += blocks(&tab[i].st);
        printf("total %4d\n", sum);
    }
    for (i = from; i < n; i++) {
        struct stat *s = &tab[i].st;
        int m = s->st_mode;
        if (sf && !lf) printf("%4d ", tab[i].bad ? 0 : blocks(s));
        if (lf && tab[i].bad) printf("?  ");
        else if (lf) {
            printf("%3d ", s->st_ino);
            putchar(m & S_DIR ? 'd' : m & S_LARGE ? 'l' : 's');
            putchar(m & S_SUID ? 'u' : m & S_EXEC ? 'x' : '-');
            putchar(m & S_UREAD ? 'r' : '-');
            putchar(m & S_UWRITE ? 'w' : '-');
            putchar(m & S_OREAD ? 'r' : '-');
            putchar(m & S_OWRITE ? 'w' : '-');
            if (!uf && (u = uidname(s->st_uid))) printf("%3d %-6s", s->st_nlink, u);
            else printf("%3d %-6d", s->st_nlink, s->st_uid);
            t = s->st_mtime / 60;
            printf("%7d %.12s ", st_length(s), ctime(&t) + 4);
        }
        printf("%s\n", tab[i].name);
    }
    n = from;
}

static void listdir(char *d, int head)
{
    struct { unsigned short ino; char name[8]; } e;
    char nm[9];
    int f = open(d, 0), from = n;
    if (f < 0) { printf("%s unreadable\n", d); return; }
    if (head) printf("%s:\n", d);
    while (read(f, &e, 10) == 10) {
        if (!e.ino || (e.name[0] == '.' && !af)) continue;
        memcpy(nm, e.name, 8), nm[8] = 0;
        add(d, nm);
    }
    close(f);
    list(from, 1);
}

int main(int argc, char **argv)
{
    int i, k, nd = 0;
    char *p, **dirs;

    while (argc > 1 && argv[1][0] == '-') {
        for (p = argv[1] + 1; *p; p++) switch (*p) {
        case 'l': lf = 1; break;
        case 't': tf = 1; break;
        case 'a': af = 1; break;
        case 's': sf = 1; break;
        case 'd': df = 1; break;
        case 'u': uf = 1; break;
        }
        argc--, argv++;
    }
    if (argc < 2) {
        if (df) add(0, "."), list(0, 0);
        else listdir(".", 0);
        return 0;
    }
    for (i = 1; i < argc; i++) add(0, argv[i]);
    if (!df) {
        dirs = malloc((n + 1) * sizeof *dirs);
        for (i = k = 0; i < n; i++)
            if (tab[i].st.st_mode & S_DIR) dirs[nd++] = tab[i].name;
            else tab[k++] = tab[i];
        n = k;
    }
    k = n;
    if (n) list(0, 0);
    for (i = 0; i < nd; i++) {
        if (k || i) printf("\n");
        listdir(dirs[i], argc > 2);
    }
    return 0;
}
