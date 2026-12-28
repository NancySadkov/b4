/* 64 bit arithmetic the compiler calls for */

typedef unsigned long long U;
typedef union { U ll; struct { unsigned lo, hi; } s; double d; } W;

U __divmod(U, U, U *), __fixunsdfdi(double);

U __divmod(U n, U d, U *rem)
{
    W a, b, q, r;
    unsigned x, k;
    int i;

    a.ll = n, b.ll = d;
    q.ll = 0, r.ll = 0;
    if (!b.s.hi) {
        if (!a.s.hi) {
            q.s.lo = a.s.lo / b.s.lo;    /* traps on zero */
            r.s.lo = a.s.lo % b.s.lo;
            goto done;
        }
        if (b.s.lo < 65536) {
            k = b.s.lo;
            q.s.hi = a.s.hi / k, x = a.s.hi % k;
            x = x << 16 | a.s.lo >> 16;
            q.s.lo = x / k << 16, x = x % k;
            x = x << 16 | a.s.lo & 65535;
            q.s.lo |= x / k, r.s.lo = x % k;
            goto done;
        }
    }
    for (i = 0; i < 64; i++) {
        x = r.s.hi >> 31;
        r.s.hi = r.s.hi << 1 | r.s.lo >> 31;
        r.s.lo = r.s.lo << 1 | a.s.hi >> 31;
        a.s.hi = a.s.hi << 1 | a.s.lo >> 31;
        a.s.lo = a.s.lo << 1 | q.s.hi >> 31;
        q.s.hi = q.s.hi << 1 | q.s.lo >> 31;
        q.s.lo <<= 1;
        if (x || r.s.hi > b.s.hi || r.s.hi == b.s.hi && r.s.lo >= b.s.lo) {
            r.ll -= b.ll;
            q.s.lo |= 1;
        }
    }
    a.ll = 0;
done:
    if (rem)
        *rem = r.ll;
    return q.ll;
}

U __udivdi3(U a, U b) { return __divmod(a, b, 0); }
U __umoddi3(U a, U b) { U r; __divmod(a, b, &r); return r; }

long long __divdi3(long long a, long long b)
{
    U q = __divmod(a < 0 ? -a : a, b < 0 ? -b : b, 0);
    return (a < 0) != (b < 0) ? -q : q;
}

long long __moddi3(long long a, long long b)
{
    U r;
    __divmod(a < 0 ? -a : a, b < 0 ? -b : b, &r);
    return a < 0 ? -r : r;
}

U __ashldi3(U a, int n)
{
    W u;
    u.ll = a;
    if (n >= 32)
        u.s.hi = u.s.lo << n - 32, u.s.lo = 0;
    else if (n)
        u.s.hi = u.s.hi << n | u.s.lo >> 32 - n, u.s.lo <<= n;
    return u.ll;
}

U __lshrdi3(U a, int n)
{
    W u;
    u.ll = a;
    if (n >= 32)
        u.s.lo = u.s.hi >> n - 32, u.s.hi = 0;
    else if (n)
        u.s.lo = u.s.lo >> n | u.s.hi << 32 - n, u.s.hi >>= n;
    return u.ll;
}

long long __ashrdi3(long long a, int n)
{
    W u;
    u.ll = a;
    if (n >= 32)
        u.s.lo = (int)u.s.hi >> n - 32, u.s.hi = (int)u.s.hi >> 31;
    else if (n)
        u.s.lo = u.s.lo >> n | u.s.hi << 32 - n, u.s.hi = (int)u.s.hi >> n;
    return u.ll;
}

double __floatundidf(U a)
{
    /* halve it, keeping the lost bit for the rounding */
    if ((long long)a >= 0)
        return (long long)a;
    return (double)(long long)(a >> 1 | a & 1) * 2;
}

float __floatundisf(U a)
{
    if ((long long)a >= 0)
        return (long long)a;
    return (float)(long long)(a >> 1 | a & 1) * 2;
}

U __fixunsdfdi(double d)
{
    if (d < 9223372036854775808.0)
        return (long long)d;
    return (U)(long long)(d - 9223372036854775808.0) + (1ULL << 63);
}

U __fixunssfdi(float f) { return __fixunsdfdi(f); }
