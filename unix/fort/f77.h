/* what fc1 writes needs this; the functions are in libf.a */
double sqrt(double), sin(double), cos(double), tan(double), atan(double), atan2(double, double);
double exp(double), log(double), pow(double, double);
double f_abs(double), f_tanh(double), f_log10(double), f_amod(double, double), f_sign(double, double), f_dim(double, double);
double f_dpow(double, int), f_max(int, ...), f_min(int, ...);
int f_iabs(int), f_mod(int, int), f_isign(int, int), f_idim(int, int), f_ipow(int, int), f_imax(int, ...), f_imin(int, ...);
int f_idiv(int, int);
void f_io(int rd, int unit, char *fmt);
int f_end(void);
void f_end1(void), f_wi(int), f_wd(double), f_wl(int), f_ws(char *), f_ri(int *), f_rd(double *), f_rl(int *);
void f_stop(char *), f_pause(char *), f_rew(int), f_eof(int), f_bsp(int);
