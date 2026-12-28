/* sum -- sum of the bytes of files, and their blocks */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
int main(int argc, char **argv)
{
    static unsigned char b[512];
    int i, j, f, n, s, k, bad = 0;
    if (argc < 2) { printf("oprd\n"); return 1; }
    for (i = 1; i < argc; i++) {
        if ((f = open(argv[i], 0)) < 0) { printf("%s ?\n", argv[i]); bad = 1; continue; }
        for (s = k = 0; (n = read(f, b, 512)) > 0; k++) for (j = 0; j < n; j++) s += b[j];
        close(f);
        s = (s & 0xffff) + (s >> 16), s = (s & 0xffff) + (s >> 16);
        printf("%d %d", s, k);
        if (argc > 2) printf(" %s", argv[i]);
        printf("\n");
    }
    return bad;
}
