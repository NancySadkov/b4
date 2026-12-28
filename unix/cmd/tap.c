/* tap -- save files on a tape: tap [key] [name ...]
   r write (all of / without names), u if newer, d delete, x extract, t list
   0-7 which tape, v verbose, w wait for y before each, c with a new directory
   Block 0 is free, 1 to 24 are the directory, 8 entries in a block */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"
#define NENT 192
static struct ent {
    char nm[40];
    unsigned short mode; unsigned char uid, used;
    int size, time, at, sum, spare;
} d[NENT];                              /* 64 bytes each */
static int fd, v, w, nblk, bad, key = 't';

static void die(char *s) { printf("%s\n", s); exit(1); }
static void rdb(int b, void *p) { lseek(fd, b, 0); if (read(fd, p, 512) != 512) die("Tape read error"); }
static void wrb(int b, void *p) { lseek(fd, b, 0); if (write(fd, p, 512) != 512) die("Tape write error"); }
static int blks(struct ent *e) { return (e->size + 511) / 512; }
static int chk(struct ent *e) { int s = 0, i; for (i = 0; i < 16; i++) s += ((int *)e)[i]; return s; }

static int ask(char *c, char *nm)
{
    char b[64];
    int n;
    if (v || w) printf("%s %s", c, nm);
    if (!w) { if (v) printf("\n"); return 1; }
    printf(" ");
    fflush(stdout);
    if ((n = read(0, b, 64)) <= 0 || b[0] == 'x') exit(bad);
    return b[0] == 'y';
}

static int alloc(int n)                 /* room for n blocks, first fit */
{
    int at = 25, i, hit;
    do for (hit = i = 0; i < NENT; i++)
        if (d[i].used && at < d[i].at + blks(&d[i]) && d[i].at < at + n) at = d[i].at + blks(&d[i]), hit = 1;
    while (hit);
    if (at + n > nblk) die("Tape overflow");
    return at;
}

static void put(char *nm)
{
    struct stat s;
    int i, k = -1, f, b;
    char buf[512], p[300];
    if (stat(nm, &s) < 0) { printf("%s -- Cannot open file\n", nm); bad = 1; return; }
    if (s.st_mode & S_DIR) {
        if ((f = open(nm, 0)) < 0) { printf("%s -- Cannot open file\n", nm); bad = 1; return; }
        while (read(f, buf, 10) == 10) {
            char n[9];
            memcpy(n, buf + 2, 8), n[8] = 0;
            if (!*(unsigned short *)buf || n[0] == '.') continue;
            if (pathcat(p, sizeof p, strcmp(nm, ".") ? nm : "", n)) put(p);
        }
        close(f);
        return;
    }
    if (s.st_ino <= 40) return;         /* not the special files */
    if (strlen(nm) >= 40) { printf("%s: name too long\n", nm); bad = 1; return; }
    for (i = 0; i < NENT; i++) if (d[i].used) { if (!strcmp(d[i].nm, nm)) { k = i; break; } } else if (k < 0) k = i;
    if (k < 0) die("Directory overflow");
    if (d[k].used && key == 'u' && d[k].time >= s.st_mtime) return;
    if ((f = open(nm, 0)) < 0) { printf("%s -- Cannot open file\n", nm); bad = 1; return; }
    if (!ask(d[k].used ? "r" : "a", nm)) { close(f); return; }
    d[k].used = 0;
    b = alloc((st_length(&s) + 511) / 512);
    memset(&d[k], 0, sizeof *d);
    strcpy(d[k].nm, nm);
    d[k].mode = s.st_mode & 077, d[k].uid = s.st_uid, d[k].size = st_length(&s), d[k].time = s.st_mtime;
    d[k].at = b, d[k].used = 1;
    for (i = 0; i < d[k].size; i += 512) {
        memset(buf, 0, 512);
        if (read(f, buf, 512) <= 0) { printf("%s -- Phase error\n", nm); bad = 1; break; }
        wrb(b++, buf);
    }
    close(f);
}

static void mkdirs(char *p)             /* the directories a name needs */
{
    char *s, *av[3];
    for (s = strchr(p + 1, '/'); s; s = strchr(s + 1, '/')) {
        *s = 0;
        if (!isdir(p)) av[0] = "mkdir", av[1] = p, av[2] = 0, call("/bin/mkdir", av);
        *s = '/';
    }
}

static int cmp(const void *a, const void *b) { return strcmp(((struct ent *)a)->nm, ((struct ent *)b)->nm); }

int main(int argc, char **argv)
{
    char dev[] = "/dev/tap0", *p, buf[512];
    int i, j, n, f, c = 0;
    if (argc > 1) {
        for (p = argv[1] + (argv[1][0] == '-'); *p; p++)
            if (strchr("rudxt", *p)) key = *p;
            else if (*p == 'v') v = 1; else if (*p == 'w') w = 1; else if (*p == 'c') c = 1;
            else if (*p >= '0' && *p <= '7') dev[8] = *p;
            else if (*p != 'm') die("Bad usage");
        argc--, argv++;
    }
    argc--, argv++;
    if ((fd = open(dev, 2)) < 0) die("Tape open error");
    for (nblk = 1 << 15, i = 0; i < nblk; ) {   /* how long is it */
        int m = (i + nblk) / 2;
        lseek(fd, m, 0);
        if (read(fd, buf, 512) == 512) i = m + 1; else nblk = m;
    }
    if (nblk < 26) die("Tape open error");
    if (!c) for (i = 0; i < 24; i++) rdb(1 + i, (char *)d + 512 * i);
    for (i = 0; i < NENT; i++) if (d[i].used && (d[i].used != 1 || chk(&d[i]) || d[i].size < 0)) die("Directory checksum");
    switch (key) {
    case 'r': case 'u':
        if (!argc) put("/");
        for (i = 0; i < argc; i++) put(argv[i]);
        break;
    case 'd': case 'x': case 't':
        if (key == 't') qsort(d, NENT, sizeof *d, cmp);
        if (key == 't' && v) printf("  MODE UID   SIZE  TAPA DATE            NAME\n");
        for (j = 0; j < argc; j++) {
            for (n = i = 0; i < NENT; i++) if (d[i].used && !strncmp(d[i].nm, argv[j], strlen(argv[j]))) n++;
            if (!n) printf("%s not found\n", argv[j]), bad = 1;
        }
        for (i = 0; i < NENT; i++) {
            int l = 0;
            if (!d[i].used) continue;
            for (j = 0; j < argc; j++) if (l = strlen(argv[j]), !strncmp(d[i].nm, argv[j], l) && (!d[i].nm[l] || d[i].nm[l] == '/' || l && argv[j][l-1] == '/')) break;
            if (argc && j == argc) continue;
            if (key == 't') {
                time_t t = d[i].time / 60;
                if (v) printf("%6o %3d %6d %5d %.15s ", d[i].mode, d[i].uid, d[i].size, d[i].at, ctime(&t) + 4);
                printf("%s\n", d[i].nm);
            } else if (key == 'd') { if (ask("d", d[i].nm)) d[i].used = 0; }
            else {
                if (!ask("x", d[i].nm)) continue;
                mkdirs(d[i].nm);
                unlink(d[i].nm);
                if ((f = creat(d[i].nm, d[i].mode)) < 0) { printf("%s -- Cannot open file\n", d[i].nm); bad = 1; continue; }
                for (n = 0; n < d[i].size; n += 512) {
                    int k = d[i].size - n;
                    rdb(d[i].at + n / 512, buf);
                    if (k > 512) k = 512;
                    if (write(f, buf, k) != k) { printf("%s: write error\n", d[i].nm); bad = 1; break; }
                }
                close(f);
                chown(d[i].nm, d[i].uid);
                mdate(d[i].nm, d[i].time);
            }
        }
        if (key == 't') {
            int nf = 0, used = 0, last = 0;
            for (i = 0; i < NENT; i++) if (d[i].used) { nf++, used += blks(&d[i]); if (d[i].at + blks(&d[i]) > last) last = d[i].at + blks(&d[i]); }
            printf("%4d entries\n%4d used\n%4d free\n%4d last\n", nf, used, nblk - 25 - used, last);
        }
    }
    if (key != 't' && key != 'x') {
        for (i = 0; i < NENT; i++) {
            if (!d[i].used) memset(&d[i], 0, sizeof *d);
            d[i].sum = 0;
            if (d[i].used) d[i].sum = -chk(&d[i]);
        }
        for (i = 0; i < 24; i++) wrb(1 + i, (char *)d + 512 * i);
    }
    if (v) printf("END\n");
    return bad;
}
