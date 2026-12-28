/* check -- see whether a file system is consistent
   check [device [block ...]]: also tells which files have the blocks */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#define U16(p) ((p)[0] | (p)[1] << 8)
static unsigned char sb[1024], blk[512], used[65536 / 8];
static int fd, nblk, nind, nused, bad, *want, nwant;
static int rd(int n, void *b)
{
    lseek(fd, n, 0);
    if (read(fd, b, 512) != 512) { printf("block %d can't read\n", n); bad = 1; return -1; }
    return 0;
}
static int mark(int b, int i)
{
    int k;
    for (k = 0; k < nwant; k++) if (want[k] == b) printf("%d arg; i = %d\n", b, i);
    if (b < 2 || b >= nblk) { printf("%d bad; i = %d\n", b, i); bad = 1; return -1; }
    if (used[b >> 3] >> (b & 7) & 1) { printf("%d dup; i = %d\n", b, i); bad = 1; return 0; }
    used[b >> 3] |= 1 << (b & 7);
    nused++;
    return 0;
}
static void check(char *dev)
{
    int i, j, k, nmap, nimap, last, files = 0, large = 0, nfree = 0, missing = 0, ni, first;
    unsigned char ib[512], in[512];
    if ((fd = open(dev, 0)) < 0 || read(fd, sb, 1024) != 1024) { printf("Cannot open file system\n"); bad = 1; return; }
    nmap = U16(sb);
    if (!nmap || nmap > 996 || (nimap = U16(sb + 2 + nmap)) > 996 - nmap) { printf("Not a file system\n"); bad = 1; return; }
    nblk = nmap * 8, ni = nimap * 8 + 40;
    memset(used, 0, sizeof used);
    nind = nused = 0;
    first = (ni + 31 >> 4) + 1;
    last = nblk;                        /* a kernel may be at the end */
    if (!rd(nblk - 1, blk) && *(unsigned *)blk == 0x62347531) last = *(unsigned *)(blk + 4);
    for (i = 1; i <= ni; i++) {
        unsigned char *p = in + (i + 31 & 15) * 32;
        if (i == 1 || !(i + 31 & 15)) if (rd(i + 31 >> 4, in)) continue;
        if (i > 40) {
            j = sb[4 + nmap + (i - 41 >> 3)] >> (i - 41 & 7) & 1;
            if (j != (U16(p) >> 15)) printf("i-node %d: map says %s\n", i, j ? "used" : "free"), bad = 1;
        }
        if (!(U16(p) & 0100000) || i <= 40) continue;
        files++;
        if (U16(p) & 010000) large++;
        for (j = 0; j < 8; j++) {
            if (!(k = U16(p + 6 + 2 * j))) continue;
            if (mark(k, i)) continue;
            if (U16(p) & 010000) {
                nind++;
                if (rd(k, ib)) continue;
                for (k = 0; k < 256; k++) if (U16(ib + 2 * k)) mark(U16(ib + 2 * k), i);
            }
        }
    }
    for (i = first; i < last; i++) {
        j = sb[2 + (i >> 3)] >> (i & 7) & 1, k = used[i >> 3] >> (i & 7) & 1;
        nfree += j;
        if (j && k) printf("%d free, but in a file\n", i), bad = 1;
        if (!j && !k) missing++;
    }
    printf("%6d files\n%6d large\n%6d indirect\n%6d used\n%6d free\n%6d missing\n", files, large, nind, nused, nfree, missing);
    close(fd);
}
int main(int argc, char **argv)
{
    int i;
    if (argc < 2) {
        printf("RF:\n"), check("/dev/rf0");
        if ((i = open("/dev/rk0", 0)) >= 0 && read(i, sb, 512) == 512) printf("RK:\n"), check("/dev/rk0");
        return bad;
    }
    want = malloc(argc * sizeof *want);
    for (i = 2; i < argc; i++) want[nwant++] = atoi(argv[i]);
    check(argv[1]);
    return bad;
}
