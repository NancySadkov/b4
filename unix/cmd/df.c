/* df -- free blocks: df [filesystem] */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
static int df(char *d)
{
    static unsigned char b[1024];
    int f, i, k, n = 0;
    if ((f = open(d, 0)) < 0) return -1;
    if (read(f, b, 1024) != 1024 || (k = b[0] | b[1] << 8) > 996) { close(f); return -1; }
    for (i = 0; i < 8 * k; i++) n += b[2 + (i >> 3)] >> (i & 7) & 1;
    close(f);
    return n;
}
int main(int argc, char **argv)
{
    int n;
    if (argc > 1) {
        if ((n = df(argv[1])) < 0) { printf("%s ?\n", argv[1]); return 1; }
        printf("%d\n", n);
        return 0;
    }
    n = df("/dev/rf0");
    printf("%d", n < 0 ? 0 : n);
    if ((n = df("/dev/rk0")) >= 0) printf("+%d", n);
    printf("\n");
    return 0;
}
