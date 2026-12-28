/* mkfs -- make a disk image with a first edition file system

   mkfs image blocks inodes [-k kernel] list

   Lines of the list (paths on the image are absolute):
     d path mode uid             directory
     f path mode uid hostfile    file
     t path mode uid hostfile    text file, carriage returns are dropped
     l path oldpath              link
     s path number               special file (i-node 1 to 40)
   Modes are octal: 040 set uid, 020 exec, 010 4 owner r w, 2 1 others.
   License: CC0 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "b4isa.h"

typedef unsigned char u8;
typedef unsigned short u16;

static u8 *img;
static int nblk, nino, nblkmap, ninomap, nextb, nexti = 41, last;
static int line;

static void die(const char *s, const char *t)
{
    fprintf(stderr, "mkfs: ");
    if (line) fprintf(stderr, "line %d: ", line);
    fprintf(stderr, s, t);
    fprintf(stderr, "\n");
    exit(1);
}

static u8 *ino(int i) { return img + (i + 31) * 32; }
static int g16(u8 *p) { return p[0] | p[1] << 8; }
static void p16(u8 *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void p32(u8 *p, unsigned v) { p16(p, v); p16(p + 2, v >> 16); }
static int isize(u8 *n) { return g16(n + 4) | g16(n + 30) << 16; }

static int alloc(void)
{
    if (nextb >= last) die("the disk is full", 0);
    img[2 + (nextb >> 3)] &= ~(1 << (nextb & 7));
    return nextb++;
}

static u8 *block(u8 *n, int k)          /* block k of a file, made if need be */
{
    int i;
    u8 *p;
    if (k >= 8 * 256) die("file too large", 0);
    if (k >= 8 && !(g16(n) & 010000)) {
        i = alloc();
        memcpy(img + i * 512, n + 6, 16);
        memset(n + 6, 0, 16);
        p16(n + 6, i);
        p16(n, g16(n) | 010000);
    }
    p = n + 6 + 2 * k;
    if (g16(n) & 010000) {
        p = n + 6 + 2 * (k >> 8);
        if (!g16(p)) p16(p, alloc());
        p = img + g16(p) * 512 + 2 * (k & 255);
    }
    if (!g16(p)) p16(p, alloc());
    return img + g16(p) * 512;
}

static void append(int i, const void *d, int len)
{
    u8 *n = ino(i);
    int at = isize(n), m;
    while (len) {
        m = 512 - (at & 511);
        if (m > len) m = len;
        memcpy(block(n, at >> 9) + (at & 511), d, m);
        d = (char *)d + m, at += m, len -= m;
    }
    p16(n + 4, at), p16(n + 30, at >> 16);
}

static int lookup(int dir, const char *nm)
{
    u8 *n = ino(dir), *e;
    int o;
    for (o = 0; o < isize(n); o += 10) {
        u8 b[10];
        int k;
        for (k = 0; k < 10; k++)
            e = block(n, (o + k) >> 9) + ((o + k) & 511), b[k] = *e;
        if (g16(b) && !strncmp((char *)b + 2, nm, 8)) return g16(b);
    }
    return 0;
}

static int namei(char *path, char *lastpart)    /* the directory it is in */
{
    int d = 41;
    char *p = path, nm[64];
    if (*p != '/') die("%s: must begin with /", path);
    for (;;) {
        int k = 0;
        while (*p == '/') p++;
        while (*p && *p != '/' && k < 63) nm[k++] = *p++;
        nm[k] = 0;
        if (!*p) { strcpy(lastpart, nm); return d; }
        if (!(d = lookup(d, nm))) die("no directory for %s", path);
    }
}

static void enter(int dir, const char *nm, int i)
{
    u8 e[10] = {0};
    int k;
    if (lookup(dir, nm)) die("%s: is there already (names have 8 characters)", nm);
    p16(e, i);
    for (k = 0; k < 8 && nm[k]; k++) e[2 + k] = nm[k];
    append(dir, e, 10);
    ino(i)[2]++;
}

static unsigned tim;
static int newino(int mode, int uid)
{
    int i = nexti++;
    u8 *n;
    if (i >= 41 + nino) die("no more i-nodes", 0);
    img[4 + nblkmap + (i - 41) / 8] |= 1 << ((i - 41) & 7);
    n = ino(i);
    p16(n, 0100000 | mode);
    n[3] = uid;
    p32(n + 22, tim), p32(n + 26, tim);
    return i;
}

static u8 *slurp(const char *f, int *len, int pad)
{
    FILE *fp = fopen(f, "rb");
    u8 *b;
    if (!fp) die("cannot open %s", f);
    fseek(fp, 0, SEEK_END);
    *len = ftell(fp);
    rewind(fp);
    b = calloc(1, *len + pad + 1);
    if (fread(b, 1, *len, fp) != *len) die("cannot read %s", f);
    fclose(fp);
    return b;
}

int main(int argc, char **argv)
{
    char ln[512], ty[8], path[128], a[256], b[64], c[256], nm[64];
    char *list = 0, *kern = 0;
    FILE *f;
    int i, n, k, len;
    u8 *d;

    if (argc < 5) {
        fprintf(stderr, "usage: mkfs image blocks inodes [-k kernel] list\n");
        return 1;
    }
    nblk = atoi(argv[2]) & ~15, nino = (atoi(argv[3]) + 15) & ~15;
    for (i = 4; i < argc; i++)
        if (!strcmp(argv[i], "-k") && i + 1 < argc) kern = argv[++i];
        else list = argv[i];
    nblkmap = nblk / 8, ninomap = nino / 8;
    if (nblk < 64 || nblkmap + ninomap > 996) die("too many blocks and i-nodes", 0);
    img = calloc(nblk, 512);
    tim = 306u * 86400 * 60 + 9 * 3600 * 60;    /* Nov 3 1971, 9:00 */
    last = nblk;
    if (kern) {
        /* it lives behind the files, and the last block tells where */
        d = slurp(kern, &len, 512);
        last = nblk - 1 - (len + 511) / 512;
        memcpy(img + last * 512, d, len);
        p32(img + (nblk - 1) * 512, 0x62347531);
        p32(img + (nblk - 1) * 512 + 4, last);
    }
    p16(img, nblkmap);
    p16(img + 2 + nblkmap, ninomap);
    nextb = (40 + nino + 31 >> 4) + 1;
    for (i = nextb; i < last; i++) img[2 + (i >> 3)] |= 1 << (i & 7);
    p32(img + 1000, tim);

    for (i = 1; i <= 22; i++) {
        d = ino(i);
        p16(d, 0100017), d[3] = 0;
        p32(d + 22, tim), p32(d + 26, tim);
    }
    i = newino(040016, 0);
    enter(i, "..", i);
    enter(i, ".", i);

    if (!list || !(f = fopen(list, "r"))) die("cannot open the list", 0);
    while (fgets(ln, sizeof ln, f)) {
        line++;
        n = sscanf(ln, "%7s %127s %255s %63s %255s", ty, path, a, b, c);
        if (n < 1 || *ty == '#') continue;
        if (n < 3) die("bad line", 0);
        k = namei(path, nm);
        switch (*ty) {
        case 'd':
            i = newino(040000 | strtol(a, 0, 8), atoi(b));
            enter(k, nm, i);
            enter(i, "..", k);
            enter(i, ".", i);
            break;
        case 'f': case 't':
            if (n < 5) die("bad line", 0);
            d = slurp(c, &len, 0);
            if (*ty == 't') {
                int j, m = 0;
                for (j = 0; j < len; j++) if (d[j] != '\r') d[m++] = d[j];
                len = m;
            }
            i = newino(strtol(a, 0, 8), atoi(b));
            enter(k, nm, i);
            append(i, d, len);
            free(d);
            break;
        case 'l': {
            char o[64];
            int od = namei(a, o);
            if (!(i = lookup(od, o))) die("%s does not exist", a);
            enter(k, nm, i);
            break;
        }
        case 's':
            enter(k, nm, atoi(a));
            break;
        default:
            die("bad line", 0);
        }
    }
    fclose(f);
    line = 0;
    if (!(f = fopen(argv[1], "wb"))) die("cannot write %s", argv[1]);
    if (fwrite(img, 512, nblk, f) != nblk || fclose(f)) die("cannot write %s", argv[1]);
    printf("%s: %d blocks, %d free; %d files\n", argv[1], nblk, last - nextb, nexti - 41);
    return 0;
}
