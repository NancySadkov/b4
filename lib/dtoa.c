/* binary to decimal, exactly: a double is an integer times a power of two,
   kept here as decimal digits, nine to a word */
#include <string.h>

#define BIG 1000000000u
#define INTW 36                 /* words before the point */
#define FRAW 122                /* and after it */

static unsigned d[INTW + FRAW];

/* the digit with weight 10^p */
static int digit(int p)
{
    int i = p >= 0 ? p / 9 : -((8 - p) / 9), k = p - i * 9;
    unsigned v;
    i = INTW - 1 - i;
    if (i < 0 || i >= INTW + FRAW)
        return 0;
    for (v = d[i]; k; k--)
        v /= 10;
    return v % 10;
}

/* round so that 10^p is the last digit */
static void round(int p)
{
    int i, k, up;
    unsigned m, c;
    k = digit(p - 1);
    up = k > 5;
    if (k == 5) {
        for (i = p - 2; i % 9 && !up; i--)
            up = digit(i) != 0;
        up |= digit(i) != 0;
        for (k = INTW - (i >= 0 ? i / 9 : -((8 - i) / 9)); !up && k < INTW + FRAW; k++)
            if (k >= 0)
                up = d[k] != 0;
        up |= digit(p) & 1;
    }
    if (!up)
        return;
    k = p >= 0 ? p / 9 : -((8 - p) / 9);
    for (m = 1, i = p - k * 9; i; i--)
        m *= 10;
    /* what is below p is not looked at any more */
    for (i = INTW - 1 - k, c = m; c && i >= 0; i--) {
        if (i >= INTW + FRAW)
            return;
        d[i] += c;
        if ((c = d[i] >= BIG))
            d[i] -= BIG;
    }
}

int __dtoa(double *vp, int fmt, int prec, int alt, char *out)
{
    double v = *vp;
    union { double d; unsigned w[2]; } u;
    int e, i, k, hi, lo, x, g = 0, upper = fmt < 'a';
    unsigned long long t;
    unsigned c;
    char *p = out;

    u.d = v;
    e = u.w[1] >> 20 & 2047;
    if (e == 2047) {
        strcpy(out, u.w[0] || u.w[1] & 0xfffff ? "nan" : "inf");
        if (upper)
            for (; *p; p++) *p -= 32;
        return 3;
    }
    if (upper)
        fmt += 32;
    memset(d, 0, sizeof d);
    c = u.w[1] & 0xfffff;
    if (e)
        c |= 0x100000;
    else
        e = 1;
    e -= 1075;
    t = (unsigned long long)c << 32 | u.w[0];
    d[INTW - 1] = t % BIG, t /= BIG;
    d[INTW - 2] = t % BIG, d[INTW - 3] = t / BIG;
    hi = t ? INTW - 3 : INTW - 1, lo = INTW;
    for (; e > 0; e -= k) {
        k = e > 29 ? 29 : e;
        for (t = 0, i = INTW - 1; i >= hi || t; i--) {
            t += (unsigned long long)d[i] << k;
            d[i] = t % BIG, t /= BIG;
            if (i < hi) hi = i;
        }
    }
    for (; e < 0; e += k) {
        k = -e > 9 ? 9 : -e;
        for (c = 0, i = hi; i < lo || c; i++) {
            unsigned r = d[i] & (1 << k) - 1;
            d[i] = (d[i] >> k) + c * (BIG >> k);
            c = r;
            if (i >= lo) lo = i + 1;
        }
        while (hi < lo && !d[hi])
            hi++;
    }
    /* x: weight of the first digit */
    while (hi < INTW + FRAW && !d[hi])
        hi++;
    if (hi == INTW + FRAW)
        x = 0;
    else
        for (x = (INTW - 1 - hi) * 9 + 8; !digit(x); x--)
            ;
    if (fmt == 'g') {
        g = 1;
        if (prec == 0)
            prec = 1;
        round(x - prec + 1);
        if (v != 0 && digit(x + 1))
            x++;
        if (x < -4 || x >= prec)
            fmt = 'e', prec--;
        else
            fmt = 'f', prec = prec - 1 - x;
        if (!alt)
            for (; prec > 0 && !digit(fmt == 'e' ? x - prec : -prec); prec--)
                ;
    } else if (fmt == 'e') {
        round(x - prec);
        if (v != 0 && digit(x + 1))
            x++;
    } else {
        round(-prec);
        if (digit(x + 1))
            x++;
    }
    i = fmt == 'e' || x < 0 && fmt == 'f' ? 0 : x;
    if (fmt == 'e') {
        *p++ = '0' + digit(x);
        k = x;
    } else {
        for (; i >= 0; i--)
            *p++ = '0' + digit(i);
        k = 0;
    }
    if (prec > 0 || alt)
        *p++ = '.';
    for (i = 1; i <= prec; i++)
        *p++ = '0' + digit(k - i);
    if (fmt == 'e') {
        *p++ = upper ? 'E' : 'e';
        *p++ = x < 0 ? '-' : '+';
        if (x < 0) x = -x;
        if (x >= 100) *p++ = '0' + x / 100, x %= 100;
        *p++ = '0' + x / 10;
        *p++ = '0' + x % 10;
    }
    return p - out;
}

/* the compiler asks for __fltused in a file that passes a floating point
   argument; without it printf does not know %e, %f and %g */
int __fltused;
extern int (*__dtoafn)(double *, int, int, int, char *);
__attribute__((constructor)) static void use(void) { __dtoafn = __dtoa; }
