/* the system counts sixtieths of a second since the start of 1971 */
#include <time.h>
#include <sys/time.h>
#include <stdio.h>

extern unsigned __time(void);

time_t time(time_t *t)
{
    time_t v = __time() / 60;
    if (t)
        *t = v;
    return v;
}

int gettimeofday(struct timeval *tv, void *tz)
{
    unsigned v = __time();
    tv->tv_sec = v / 60;
    tv->tv_usec = v % 60 * 16667;
    return 0;
}

struct tm *localtime(const time_t *t)
{
    static const char mdays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    static struct tm m;
    int d = *t / 86400, s = *t % 86400, n;
    m.tm_hour = s / 3600, m.tm_min = s / 60 % 60, m.tm_sec = s % 60;
    m.tm_wday = (d + 5) % 7;        /* it was a friday */
    m.tm_isdst = 0;
    for (m.tm_year = 71; d >= (n = m.tm_year % 4 ? 365 : 366); m.tm_year++)
        d -= n;
    m.tm_yday = d;
    for (m.tm_mon = 0; d >= (n = mdays[m.tm_mon] + (m.tm_mon == 1 && m.tm_year % 4 == 0)); m.tm_mon++)
        d -= n;
    m.tm_mday = d + 1;
    return &m;
}

struct tm *gmtime(const time_t *t) { return localtime(t); }

/* "Fri Jan  1 00:00:00", as date and ls print it */
char *asctime(const struct tm *m)
{
    static char b[32];
    sprintf(b, "%.3s %.3s %2d %02d:%02d:%02d",
        "SunMonTueWedThuFriSat" + 3 * m->tm_wday,
        "JanFebMarAprMayJunJulAugSepOctNovDec" + 3 * m->tm_mon,
        m->tm_mday, m->tm_hour, m->tm_min, m->tm_sec);
    return b;
}

char *ctime(const time_t *t) { return asctime(localtime(t)); }
