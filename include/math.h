#ifndef _MATH_H
#define _MATH_H
#define HUGE_VAL 1e500
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define M_LN2 0.69314718055994530942
#define M_E 2.7182818284590452354
double ldexp(double, int);
double frexp(double, int *);
double modf(double, double *);
double fabs(double);
double floor(double);
double ceil(double);
double fmod(double, double);
double sqrt(double);
double exp(double);
double log(double);
double log10(double);
double pow(double, double);
double sin(double);
double cos(double);
double tan(double);
double atan(double);
double atan2(double, double);
#define ldexpl ldexp
#endif
