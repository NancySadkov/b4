/* cal -- calendar: cal [month] year */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char *mon[] = { "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December" };
static char ln[8][100];
static int leap(int y) { return y % 4 == 0 && (y < 1753 || y % 100 || y % 400 == 0); }
static int jan1(int y)          /* day of the week, september 1752 changed it */
{
    int d = 4 + y + (y + 3) / 4;
    if (y > 1800) d -= (y - 1701) / 100, d += (y - 1601) / 400;
    if (y > 1752) d += 3;
    return d % 7;
}
static void month(int m, int y, int col)
{
    int days[12] = { 31, 28 + leap(y), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int d = jan1(y), i, r = 0;
    char b[4];
    for (i = 0; i < m; i++) d += y == 1752 && i == 8 ? 19 : days[i];
    d %= 7;
    for (i = 1; i <= days[m]; i++) {
        if (y == 1752 && m == 8 && i == 3) i = 14;
        sprintf(b, "%2d", i);
        memcpy(ln[r] + col + 3 * d, b, 2);
        if (++d == 7) d = 0, r++;
    }
}
static void clear(void) { int i; for (i = 0; i < 8; i++) memset(ln[i], ' ', 99), ln[i][99] = 0; }
static void put(int n)
{
    int i, k;
    for (i = 0; i < n; i++) {
        for (k = 98; k >= 0 && ln[i][k] == ' '; k--) ;
        ln[i][k + 1] = 0;
        printf("%s\n", ln[i]);
    }
}
int main(int argc, char **argv)
{
    int y, m = 0, i, k;
    char b[64];
    if (argc < 2) {
        printf("Year? ");
        fflush(stdout);
        if (!fgets(b, sizeof b, stdin)) return 1;
        y = atoi(b);
    } else if (argc == 2) y = atoi(argv[1]);
    else {
        y = atoi(argv[2]), m = atoi(argv[1]);
        if (m < 1 || m > 12) { printf("Bad month\n"); return 1; }
    }
    if (y < 1 || y > 9999) { printf("Bad Year\n"); return 1; }
    if (m) {
        printf("   %s %d\n S  M Tu  W Th  F  S\n", mon[m - 1], y);
        clear();
        month(m - 1, y, 0);
        put(6);
        return 0;
    }
    printf("\n\n\n%36d\n\n", y);
    for (i = 0; i < 12; i += 3) {
        printf("%12.3s%23.3s%23.3s\n", mon[i], mon[i + 1], mon[i + 2]);
        printf(" S  M Tu  W Th  F  S    S  M Tu  W Th  F  S    S  M Tu  W Th  F  S\n");
        clear();
        for (k = 0; k < 3; k++) month(i + k, y, 23 * k);
        put(6);
    }
    return 0;
}
