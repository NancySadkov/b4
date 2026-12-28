#include <stdio.h>
#include <string.h>
#include <stdarg.h>

extern int (*__dtoafn)(double *v, int fmt, int prec, int alt, char *out);

struct out { FILE *f; char *p, *e; int n; char b[128]; int k; };

static void flushout(struct out *o)
{
    if (o->k)
        fwrite(o->b, 1, o->k, o->f);
    o->k = 0;
}

static void outc(struct out *o, int c)
{
    o->n++;
    if (o->f) {
        o->b[o->k++] = c;
        if (o->k == sizeof o->b)
            flushout(o);
    } else if (o->p < o->e)
        *o->p++ = c;
}

static void outs(struct out *o, const char *s, int n)
{
    while (n-- > 0)
        outc(o, *s++);
}

static void pad(struct out *o, int c, int n)
{
    while (n-- > 0)
        outc(o, c);
}

static void format(struct out *o, const char *p, va_list ap)
{
    static const char low[] = "0123456789abcdef", up[] = "0123456789ABCDEF";
    char buf[512], sign[3];
    const char *s, *digits;
    int c, left, plus, space, alt, zero, w, prec, lng, n, ns, base, z;
    unsigned long long v;
    double d;

    for (; (c = *p); p++) {
        if (c != '%') {
            outc(o, c);
            continue;
        }
        left = plus = space = alt = zero = 0;
        for (;;) {
            c = *++p;
            if (c == '-') left = 1;
            else if (c == '+') plus = 1;
            else if (c == ' ') space = 1;
            else if (c == '#') alt = 1;
            else if (c == '0') zero = 1;
            else break;
        }
        w = 0, prec = -1, lng = 0;
        if (c == '*') {
            w = va_arg(ap, int), c = *++p;
            if (w < 0)
                left = 1, w = -w;
        } else
            for (; c >= '0' && c <= '9'; c = *++p)
                w = w * 10 + c - '0';
        if (c == '.') {
            prec = 0, c = *++p;
            if (c == '*')
                prec = va_arg(ap, int), c = *++p;
            else
                for (; c >= '0' && c <= '9'; c = *++p)
                    prec = prec * 10 + c - '0';
        }
        for (;; c = *++p) {
            if (c == 'l') lng++;
            else if (c == 'h') lng--;
            else if (c == 'L') ;
            else if (c == 'j') lng = 2;
            else if (c == 'z' || c == 't') ;
            else break;
        }
        ns = 0, digits = low, base = 10, z = 0;
        switch (c) {
        case 'd': case 'i':
            if (lng >= 2)
                v = va_arg(ap, long long);
            else {
                v = va_arg(ap, int);
                if (lng == -1) v = (short)v;
                if (lng == -2) v = (signed char)v;
            }
            if ((long long)v < 0)
                sign[ns++] = '-', v = -v;
            else if (plus)
                sign[ns++] = '+';
            else if (space)
                sign[ns++] = ' ';
            goto number;
        case 'p':
            alt = 1;
        case 'x':
            base = 16;
            goto uns;
        case 'X':
            base = 16, digits = up;
            goto uns;
        case 'o':
            base = 8;
        case 'u':
        uns:
            if (lng >= 2)
                v = va_arg(ap, unsigned long long);
            else {
                v = va_arg(ap, unsigned);
                if (lng == -1) v = (unsigned short)v;
                if (lng == -2) v = (unsigned char)v;
            }
            if (alt && base == 16 && v)
                sign[ns++] = '0', sign[ns++] = c == 'X' ? 'X' : 'x';
        number:
            n = sizeof buf;
            {
                unsigned u = v, h = v >> 32, r, m;
                while (h) {     /* divide in pieces of 16 bits */
                    r = h % base, h /= base;
                    r = r << 16 | u >> 16;
                    m = r / base;
                    r = r % base << 16 | u & 65535;
                    u = m << 16 | r / base;
                    buf[--n] = digits[r % base];
                }
                for (; u; u /= base)
                    buf[--n] = digits[u % base];
            }
            s = buf + n, n = sizeof buf - n;
            if (prec < 0) {
                if (n == 0) z = 1;
                if (zero && !left && w > ns + n)
                    z = w - ns - n;
            } else if (n < prec)
                z = prec - n;
            if (alt && base == 8 && z == 0)
                z = 1;
            break;
        case 'c':
            buf[0] = va_arg(ap, int);
            s = buf, n = 1;
            break;
        case 's':
            s = va_arg(ap, char *);
            if (!s)
                s = "(null)";
            for (n = 0; n != prec && s[n]; n++)
                ;
            break;
        case 'e': case 'f': case 'g': case 'E': case 'F': case 'G':
            d = va_arg(ap, double);
            {
                union { double d; unsigned w[2]; } u;
                u.d = d;
                if (u.w[1] >> 31)
                    sign[ns++] = '-', d = -d;
                else if (plus)
                    sign[ns++] = '+';
                else if (space)
                    sign[ns++] = ' ';
            }
            if (prec > 150)
                prec = 150;
            n = __dtoafn ? __dtoafn(&d, c, prec < 0 ? 6 : prec, alt, buf) : 0;
            s = buf;
            if (zero && !left && w > ns + n && buf[0] <= '9')
                z = w - ns - n;
            break;
        case 0:
            return;
        default:
            buf[0] = c;
            s = buf, n = 1;
        }
        w -= ns + z + n;
        if (!left)
            pad(o, ' ', w);
        outs(o, sign, ns);
        pad(o, '0', z);
        outs(o, s, n);
        if (left)
            pad(o, ' ', w);
    }
}

int vfprintf(FILE *f, const char *p, va_list ap)
{
    struct out o;
    o.f = f, o.n = o.k = 0;
    format(&o, p, ap);
    flushout(&o);
    return ferror(f) ? -1 : o.n;
}

int vsnprintf(char *b, size_t n, const char *p, va_list ap)
{
    struct out o;
    char none;
    if (!n)
        b = &none;
    o.f = 0, o.p = b, o.n = o.k = 0;
    o.e = n ? b + n - 1 : b;
    if (o.e < b)
        o.e = (char *)-1;
    format(&o, p, ap);
    *o.p = 0;
    return o.n;
}

int vsprintf(char *b, const char *p, va_list ap)
{
    return vsnprintf(b, 0x7fffffff, p, ap);
}

int vprintf(const char *p, va_list ap) { return vfprintf(stdout, p, ap); }

int printf(const char *p, ...)
{
    va_list ap;
    va_start(ap, p);
    return vfprintf(stdout, p, ap);
}

int fprintf(FILE *f, const char *p, ...)
{
    va_list ap;
    va_start(ap, p);
    return vfprintf(f, p, ap);
}

int sprintf(char *b, const char *p, ...)
{
    va_list ap;
    va_start(ap, p);
    return vsprintf(b, p, ap);
}

int snprintf(char *b, size_t n, const char *p, ...)
{
    va_list ap;
    va_start(ap, p);
    return vsnprintf(b, n, p, ap);
}
