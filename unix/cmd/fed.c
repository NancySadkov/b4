/* fed -- edit the associative memory of form
   n names, p name print, e name edit with ed, d name delete,
   m old new rename, q quit */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cmd.h"
#include "form.h"
static int split(char *s, char *c, char *a, char *b)
{
    char *w[3];
    int n, i, m[3] = { 7, 255, 255 };
    w[0] = c, w[1] = a, w[2] = b;
    for (n = 0; n < 3; n++) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || *s == '\n') break;
        for (i = 0; *s && *s != ' ' && *s != '\t' && *s != '\n'; s++) if (i < m[n]) w[n][i++] = *s;
        w[n][i] = 0;
    }
    return n;
}
int main()
{
    char ln[512], c[8], a[256], b[256], *t;
    struct item *i, **l;
    int n;
    load();
    while (fflush(stdout), fgets(ln, sizeof ln, stdin)) {
        a[0] = b[0] = 0;
        if ((n = split(ln, c, a, b)) < 1) continue;
        if (!strcmp(c, "q") || !strcmp(c, "fin")) return 0;
        if (!strcmp(c, "n")) { for (i = mem; i; i = i->next) printf("%s\n", i->nm); continue; }
        t = find(mem, a);
        if (!strcmp(c, "p") && t) printf("%s\n", t);
        else if (!strcmp(c, "e") && *a) {
            FILE *f = fopen("/tmp/fedtmp", "w");
            char *av[3];
            if (!f) { printf("?\n"); continue; }
            fprintf(f, "%s\n", t ? t : "");
            fclose(f);
            av[0] = "ed", av[1] = "/tmp/fedtmp", av[2] = 0;
            call("/bin/ed", av);
            t = (char *)readfile("/tmp/fedtmp", &n);
            unlink("/tmp/fedtmp");
            if (t) { if (n && t[n - 1] == '\n') t[n - 1] = 0; add(&mem, a, t); save(); }
        } else if (!strcmp(c, "d") && t) {
            for (l = &mem; strcmp((*l)->nm, a); l = &(*l)->next) ;
            *l = (*l)->next;
            save();
        } else if (!strcmp(c, "m") && t && *b && !find(mem, b)) {
            for (l = &mem; strcmp((*l)->nm, a); l = &(*l)->next) ;
            strcpy((*l)->nm = malloc(strlen(b) + 1), b);
            save();
        } else printf("?\n");
    }
    return 0;
}
