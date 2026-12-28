/* decimal to binary, exactly rounded: the number is the quotient of two
   long integers, and is divided bit by bit */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#define NW 180       /* words: 10^1100 and more */
struct big { int n; unsigned w[NW]; };

static void muladd(struct big *b, unsigned m, unsigned a)
{
    unsigned long long t = a;
    int i;
    for (i = 0; i < b->n; i++) {
        t += (unsigned long long)b->w[i] * m;
        b->w[i] = t;
        t >>= 32;
    }
    if (t && b->n < NW)
        b->w[b->n++] = t;
}

static void shl1(struct big *b)
{
    int i;
    unsigned c = 0, d;
    for (i = 0; i < b->n; i++)
        d = b->w[i] >> 31, b->w[i] = b->w[i] << 1 | c, c = d;
    if (c && b->n < NW)
        b->w[b->n++] = c;
}

static void shl(struct big *b, int n)
{
    int k = n >> 5, i;
    if (!b->n)
        return;
    if (k) {
        if (b->n + k > NW) k = NW - b->n;
        memmove(b->w + k, b->w, b->n * 4);
        memset(b->w, 0, k * 4);
        b->n += k;
    }
    for (n &= 31; n--; )
        shl1(b);
}

static int cmp(struct big *a, struct big *b)
{
    int i;
    if (a->n != b->n)
        return a->n < b->n ? -1 : 1;
    for (i = a->n; i--; )
        if (a->w[i] != b->w[i])
            return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}

static void sub(struct big *a, struct big *b)
{
    int i;
    unsigned c = 0, x, y;
    for (i = 0; i < a->n; i++) {
        x = a->w[i], y = i < b->n ? b->w[i] : 0;
        a->w[i] = x - y - c;
        c = x < y || c && x == y;
    }
    while (a->n && !a->w[a->n - 1])
        a->n--;
}

static int bits(struct big *b)
{
    int n = b->n * 32;
    unsigned w;
    if (!n)
        return 0;
    for (w = b->w[b->n - 1]; !(w & 0x80000000); w <<= 1)
        n--;
    return n;
}

/* q * 2^e with more nonzero bits below if sticky; prec bits, least exponent emin */
static double pack(unsigned long long q, int e, int sticky, int prec, int emin, int emax)
{
    int drop = 64 - prec;
    unsigned long long half, rest;
    if (!q)
        return 0;
    while (!(q >> 63))
        q <<= 1, e--;
    if (e + 63 > emax)
        return errno = ERANGE, HUGE_VAL;
    if (e + drop < emin)
        drop = emin - e;            /* denormal */
    if (drop > 64)
        return errno = ERANGE, 0;
    half = 1ULL << drop - 1;
    if (drop == 64)
        rest = q, q = 0;
    else
        rest = q & (half << 1) - 1, q >>= drop;
    if (rest > half || rest == half && (sticky || q & 1))
        q++;
    if (e + drop + prec > emax + 1 && q >> prec)
        return errno = ERANGE, HUGE_VAL;
    return ldexp(q, e + drop);
}

static double conv(const char *s, char **end, int prec, int emin, int emax)
{
    static struct big a, b;
    const char *p = s, *q, *x;
    int neg = 0, exp = 0, nd = 0, any = 0, sticky = 0, e, i, k;
    unsigned long long m;
    double d;

    while (isspace(*p))
        p++;
    if (*p == '-' || *p == '+')
        neg = *p++ == '-';
    if (!strncmp(p, "inf", 3) || !strncmp(p, "nan", 3)) {
        d = *p == 'i' ? HUGE_VAL : HUGE_VAL - HUGE_VAL;
        p += 3;
        goto done;
    }
    if (p[0] == '0' && (p[1] | 32) == 'x') {
        for (p += 2, m = 0, k = 0;; p++) {
            if (*p == '.' && !k) { k = 1; continue; }
            if (!isxdigit(*p))
                break;
            any = 1;
            i = isdigit(*p) ? *p - '0' : (*p | 32) - 'a' + 10;
            if (m >> 60)
                sticky |= i, exp += 4;
            else
                m = m << 4 | i;
            if (k)
                exp -= 4;
        }
        if (!any) {
            p = s + (neg || *s == '+') + 1, d = 0;
            goto done;
        }
        if ((*p | 32) == 'p') {
            e = strtol(p + 1, (char **)&q, 10);
            if (q != p + 1)
                exp += e, p = q;
        }
        d = pack(m, exp, sticky, prec, emin, emax);
        goto done;
    }
    a.n = b.n = 0;
    for (k = 0;; p++) {
        if (*p == '.' && !k) { k = 1; continue; }
        if (!isdigit(*p))
            break;
        any = 1;
        if (nd || *p != '0') {
            if (nd < 800) {
                if (!a.n) a.w[0] = 0, a.n = 1;
                muladd(&a, 10, *p - '0'), nd++;
            } else {
                sticky |= *p - '0';
                exp++;
            }
        }
        if (k)
            exp--;
    }
    if (!any) {
        if (end)
            *end = (char *)s;
        return 0;
    }
    if ((*p | 32) == 'e') {
        x = p + 1;
        if (*x == '-' || *x == '+')
            x++;
        if (isdigit(*x)) {
            for (e = 0; isdigit(*x); x++)
                if (e < 100000)
                    e = e * 10 + *x - '0';
            exp += p[1] == '-' ? -e : e;
            p = x;
        }
    }
    if (!nd) {
        d = 0;
        goto done;
    }
    if (nd + exp > 310) {
        d = HUGE_VAL, errno = ERANGE;
        goto done;
    }
    if (nd + exp < -330) {
        d = 0, errno = ERANGE;
        goto done;
    }
    b.w[0] = 1, b.n = 1;
    for (i = exp; i > 0; i--)
        muladd(&a, 10, 0);
    for (; i < 0; i++)
        muladd(&b, 10, 0);
    /* scale to 2^64 <= a/b*2^e < 2^66, then divide */
    e = 65 - bits(&a) + bits(&b);
    if (e > 0)
        shl(&a, e);
    else
        shl(&b, -e);
    k = bits(&a) - bits(&b);
    shl(&b, k);
    for (m = 0, i = 0; i < 64; i++) {
        m <<= 1;
        if (cmp(&a, &b) >= 0)
            sub(&a, &b), m |= 1;
        else if (!m) {
            i--;            /* a leading zero */
            k--;
            shl1(&a);
            continue;
        }
        shl1(&a);
        k--;
    }
    d = pack(m, k + 1 - e, sticky || a.n, prec, emin, emax);
done:
    if (end)
        *end = (char *)p;
    return neg ? -d : d;
}

double strtod(const char *s, char **end) { return conv(s, end, 53, -1074, 1023); }
float strtof(const char *s, char **end) { return conv(s, end, 24, -149, 127); }
long double strtold(const char *s, char **end) { return strtod(s, end); }
double atof(const char *s) { return strtod(s, 0); }
