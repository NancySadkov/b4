#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmd.h"
#include "form.h"
struct item *mem;
char *find(struct item *l, char *n)
{
    for (; l; l = l->next) if (!strcmp(l->nm, n)) return l->text;
    return 0;
}
void add(struct item **l, char *n, char *t)
{
    struct item *i;
    while (*l && strcmp((*l)->nm, n)) l = &(*l)->next;
    if (!*l) {
        if (!(i = calloc(1, sizeof *i)) || !(i->nm = malloc(strlen(n) + 1))) { printf("storage overflow\n"); exit(1); }
        strcpy(i->nm, n);
        *l = i;
    }
    if (!((*l)->text = malloc(strlen(t) + 1))) { printf("storage overflow\n"); exit(1); }
    strcpy((*l)->text, t);
}
void load(void)
{
    int n;
    char *b = (char *)readfile("form.am", &n), *p = b, *q;
    if (!b) return;
    while (p < b + n) {
        q = p + strlen(p) + 1;
        if (q >= b + n) break;
        add(&mem, p, q);
        p = q + strlen(q) + 1;
    }
}
void save(void)
{
    struct item *i;
    FILE *f = fopen("form.am", "w");
    if (!f) { printf("cannot open memory file\n"); exit(1); }
    for (i = mem; i; i = i->next) fwrite(i->nm, 1, strlen(i->nm) + 1, f), fwrite(i->text, 1, strlen(i->text) + 1, f);
    if (fclose(f)) printf("cannot open memory file\n");
}
