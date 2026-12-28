#include <math.h>

typedef union { double d; struct { unsigned lo, hi; } s; } W;

double __pow2(int), __sincos(double, int);

double __pow2(int n)       /* a normal power of two */
{
    W w;
    w.s.lo = 0, w.s.hi = n + 1023 << 20;
    return w.d;
}

double ldexp(double x, int n)
{
    while (n > 1000)
        x *= __pow2(1000), n -= 1000;
    if (n < -960) {
        /* round only once on the way to a denormal */
        W w;
        int e;
        w.d = x;
        e = (w.s.hi >> 20 & 2047) - 1023;
        while (n < -960 && e > -900) {
            int k = e + 900 < -(n + 960) ? e + 900 : -(n + 960);
            if (k > 900) k = 900;
            x *= __pow2(-k), n += k, e -= k;
        }
        if (n < -1022)
            x *= __pow2(-60), n += 60;
        if (n < -1022)
            return x * __pow2(-1022) * __pow2(-1022);
    }
    return x * __pow2(n);
}

double frexp(double x, int *e)
{
    W w;
    int k;
    *e = 0;
    if (x == 0 || x != x || x - x != 0)
        return x;
    w.d = x;
    if (!(w.s.hi >> 20 & 2047))
        w.d = x * __pow2(64), *e = -64;
    k = w.s.hi >> 20 & 2047;
    *e += k - 1022;
    w.s.hi = w.s.hi & 0x800fffff | 1022 << 20;
    return w.d;
}

double fabs(double x) { return x < 0 ? -x : x; }

double floor(double x)
{
    double y;
    if (fabs(x) >= 4503599627370496.0 || x != x)
        return x;
    y = (double)(long long)x;
    return y > x ? y - 1 : y;
}

double ceil(double x) { return -floor(-x); }

double modf(double x, double *ip)
{
    *ip = x < 0 ? ceil(x) : floor(x);
    return x - *ip;
}

double fmod(double x, double y)
{
    double r = fabs(x), z;
    int a, b;
    y = fabs(y);
    if (y == 0)
        return 0;
    frexp(y, &b);
    while (r >= y) {
        frexp(r, &a);
        z = ldexp(y, a - b);
        if (z > r)
            z = ldexp(y, a - b - 1);
        r -= z;
    }
    return x < 0 ? -r : r;
}

double sqrt(double x)
{
    double y;
    int e, i;
    if (x <= 0 || x != x || x - x != 0)
        return x < 0 ? (x - x) / (x - x) : x;
    y = frexp(x, &e);
    if (e & 1)
        y *= 2, e--;
    x = y;
    y = 0.41731 + 0.59016 * x;
    for (i = 0; i < 5; i++)
        y = 0.5 * (y + x / y);
    return ldexp(y, e / 2);
}

double exp(double x)
{
    double t, s;
    int n, i;
    if (x > 710) return HUGE_VAL;
    if (x < -746) return 0;
    n = floor(x / M_LN2 + 0.5);
    x = x - n * 0.693147180369123816490 - n * 1.90821492927058770002e-10;
    for (t = s = 1, i = 1; i < 18; i++)
        t *= x / i, s += t;
    return ldexp(s, n);
}

double log(double x)
{
    double z, y, s;
    int e, i;
    if (x <= 0)
        return x == 0 ? -HUGE_VAL : (x - x) / (x - x);
    x = frexp(x, &e);
    if (x < 0.70710678118654752440)
        x *= 2, e--;
    z = (x - 1) / (x + 1), y = z * z, s = 0;
    for (i = 27; i > 0; i -= 2)
        s = s * y + 1.0 / i;
    return 2 * z * s + e * 1.90821492927058770002e-10 + e * 0.693147180369123816490;
}

double log10(double x) { return log(x) / 2.30258509299404568402; }

double pow(double x, double y)
{
    double r;
    int n;
    if (y == floor(y) && fabs(y) < 1024) {
        n = fabs(y);
        for (r = 1; n; n >>= 1, x *= x)
            if (n & 1) r *= x;
        return y < 0 ? 1 / r : r;
    }
    return x == 0 ? 0 : exp(y * log(x));
}

double __sincos(double x, int q)
{
    double n = floor(x / M_PI_2 + 0.5), t, s;
    int i;
    x = x - n * 1.57079632673412561417e+00 - n * 6.07710050650619224932e-11;
    q += (int)fmod(n, 4) + 4;
    s = t = q & 1 ? 1 : x;
    for (i = q & 1 ? 1 : 2; i < 24; i += 2)
        t *= -x * x / (i * (i + 1)), s += t;
    return q & 2 ? -s : s;
}

double sin(double x) { return __sincos(x, 0); }
double cos(double x) { return __sincos(x, 1); }
double tan(double x) { return sin(x) / cos(x); }

double atan(double x)
{
    double y, s;
    int i, k = 0;
    if (x < 0) return -atan(-x);
    if (x > 1) return M_PI_2 - atan(1 / x);
    while (x > 0.1)
        x = x / (1 + sqrt(1 + x * x)), k++;
    for (y = x * x, s = 0, i = 21; i > 0; i -= 2)
        s = 1.0 / i - s * y;
    return ldexp(x * s, k);
}

double atan2(double y, double x)
{
    if (x > 0) return atan(y / x);
    if (x < 0) return y < 0 ? atan(y / x) - M_PI : atan(y / x) + M_PI;
    return y > 0 ? M_PI_2 : y < 0 ? -M_PI_2 : 0;
}
