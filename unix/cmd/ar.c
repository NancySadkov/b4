/* ar -- archives: ar key afile name ...
   r replace, u replace if newer, d delete, t list, x extract, p print; v tells more */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"
struct mem { char nm[17]; int time, uid, mode, size; unsigned char *b; };
static struct mem *m;
static int n;
static struct mem *add(void)
{
    if (!(m = realloc(m, (n + 1) * sizeof *m))) { printf("no memory\n"); exit(1); }
    memset(&m[n], 0, sizeof *m);
    return &m[n++];
}
static void put4(FILE *f, unsigned v) { putc(v >> 24, f), putc(v >> 16, f), putc(v >> 8, f), putc(v, f); }
static void save(char *f)
{
    FILE *o;
    int i, j, k, ns = 0, len = 0, at;
    struct obj *ob = calloc(n + 1, sizeof *ob);
    for (i = 0; i < n; i++) {
        unsigned char *c = malloc(m[i].size + 1);
        memcpy(c, m[i].b, m[i].size), c[m[i].size] = 0;
        if (m[i].size < 32 || readobj(c, m[i].size, &ob[i]) < 0) { ob[i].nsym = 0; continue; }
        for (j = k = 0; j < ob[i].nsym; j++)
            if (ob[i].sym[j].type < 'a' && ob[i].sym[j].type != 'U') ob[i].sym[k++] = ob[i].sym[j], len += strlen(ob[i].sym[j].name) + 1;
        ns += ob[i].nsym = k;
    }
    if (!(o = fopen(f, "w"))) { printf("cannot create %s\n", f); exit(1); }
    fputs("!<arch>\n", o);
    at = 8;
    if (ns) {
        k = 4 + 4 * ns + len;
        at += 60 + k + (k & 1);
        fprintf(o, "%-16s%-12d%-6d%-6d%-8o%-10d`\n", "/", 0, 0, 0, 0, k);
        put4(o, ns);
        for (i = 0; i < n; i++) { for (j = 0; j < ob[i].nsym; j++) put4(o, at); at += 60 + m[i].size + (m[i].size & 1); }
        for (i = 0; i < n; i++) for (j = 0; j < ob[i].nsym; j++) fputs(ob[i].sym[j].name, o), putc(0, o);
        if (k & 1) putc('\n', o);
    }
    for (i = 0; i < n; i++) {
        char t[20];
        sprintf(t, "%s/", m[i].nm);
        fprintf(o, "%-16.16s%-12d%-6d%-6d%-8o%-10d`\n", t, m[i].time, m[i].uid, 0, m[i].mode, m[i].size);
        fwrite(m[i].b, 1, m[i].size, o);
        if (m[i].size & 1) putc('\n', o);
    }
    if (fflush(o) || ferror(o)) { printf("write error\n"); exit(1); }
    fclose(o);
}
int main(int argc, char **argv)
{
    char *key, *p;
    int v = 0, k = 0, len, at, i, j, bad = 0;
    unsigned char *b;
    struct stat s;
    if (argc < 3) { printf("Arg count\n"); return 1; }
    key = argv[1];
    if (*key == '-') key++;
    for (p = key; *p; p++) if (*p == 'v') v = 1; else if (strchr("rudtxp", *p)) { if (*p == 'u' || !(k == 'u' && *p == 'r')) k = *p; } else if (!strchr("csl", *p)) { printf("Bad key %c\n", *p); return 1; }
    if (!k) { printf("Bad key\n"); return 1; }
    if ((b = readfile(argv[2], &len))) {
        if (len < 8 || memcmp(b, "!<arch>\n", 8)) { printf("%s -- not in archive format\n", argv[2]); return 1; }
        for (at = 8; at + 60 <= len; ) {
            struct mem *q;
            int sz = atoi((char *)b + at + 48);
            if (sz < 0 || sz > len - at - 60) { printf("phase error\n"); return 1; }
            if (b[at] != '/') {
                q = add();
                memcpy(q->nm, b + at, 16);
                q->nm[strcspn(q->nm, "/ ")] = 0;
                q->time = atoi((char *)b + at + 16), q->uid = atoi((char *)b + at + 28);
                q->mode = strtol((char *)b + at + 40, 0, 8), q->size = sz, q->b = b + at + 60;
            }
            at += 60 + sz + (sz & 1);
        }
    } else if (k != 'r' && k != 'u') { printf("%s not found\n", argv[2]); return 1; }
    else if (v) printf("creating %s\n", argv[2]);
    if (k == 'r' || k == 'u') {
        for (i = 3; i < argc; i++) {
            char *nm = lastname(argv[i]);
            for (j = 0; j < n && strncmp(m[j].nm, nm, 8); j++) ;
            if (stat(argv[i], &s) < 0 || !(b = readfile(argv[i], &len))) { printf("%s ?\n", argv[i]); bad = 1; continue; }
            if (j < n && k == 'u' && m[j].time >= s.st_mtime / 60) continue;
            if (v) printf("%c %s\n", j < n ? 'r' : 'a', argv[i]);
            if (j == n) add();
            strncpy(m[j].nm, nm, 14), m[j].time = s.st_mtime / 60, m[j].uid = s.st_uid, m[j].mode = s.st_mode & 077;
            m[j].size = len, m[j].b = b;
        }
        save(argv[2]);
        return bad;
    }
    for (i = 3; i < argc; i++) {
        for (j = 0; j < n && strncmp(m[j].nm, argv[i], 14); j++) ;
        if (j == n) printf("%s not found\n", argv[i]), bad = 1;
    }
    for (j = 0; j < n; j++) {
        for (i = 3; i < argc && strncmp(m[j].nm, argv[i], 14); i++) ;
        if (i == argc && argc > 3) continue;
        if (k == 'd') { if (argc == 3) break; if (v) printf("d %s\n", m[j].nm); m[j].b = 0; }
        else if (k == 't') {
            if (v) { time_t t = m[j].time; printf("%3d %03o %6d %.12s ", m[j].uid, m[j].mode, m[j].size, ctime(&t) + 4); }
            printf("%s\n", m[j].nm);
        } else if (k == 'p') { if (v) printf("\n<%s>\n\n", m[j].nm); fwrite(m[j].b, 1, m[j].size, stdout); }
        else {
            int f = creat(m[j].nm, m[j].mode ? m[j].mode & 077 : 017);
            if (v) printf("x %s\n", m[j].nm);
            if (f < 0 || write(f, m[j].b, m[j].size) != m[j].size) printf("%s: cannot write\n", m[j].nm), bad = 1;
            if (f >= 0) close(f);
        }
    }
    if (k == 'd') {
        for (i = j = 0; j < n; j++) if (m[j].b) m[i++] = m[j];
        n = i;
        save(argv[2]);
    }
    return bad;
}
