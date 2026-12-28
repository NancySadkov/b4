/* date -- type the date, or set it: date mmddhhmm */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
int main(int argc, char **argv)
{
    static char md[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    time_t t;
    int i, v[4], n, y;
    if (argc > 1) {
        char *s = argv[1];
        if (strlen(s) != 8 || strspn(s, "0123456789") != 8) goto bad;
        for (i = 0; i < 4; i++) v[i] = (s[2*i] - '0') * 10 + s[2*i+1] - '0';
        if (v[0] < 1 || v[0] > 12 || v[1] < 1 || v[1] > md[v[0]-1] + (v[0] == 2)
            || v[2] > 23 || v[3] > 59) goto bad;
        /* the clock is good for two years; the present one is kept */
        time(&t);
        y = localtime(&t)->tm_year;
        for (n = 0, i = 71; i < y; i++) n += i % 4 ? 365 : 366;
        for (i = 0; i < v[0] - 1; i++) n += md[i] + (i == 1 && y % 4 == 0);
        n += v[1] - 1;
        if (stime(((n * 24 + v[2]) * 60 + v[3]) * 3600u) < 0) { printf("no permission\n"); return 1; }
    }
    time(&t);
    printf("%s\n", ctime(&t));
    return 0;
bad:
    printf("?\n");
    return 1;
}
