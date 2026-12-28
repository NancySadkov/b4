/* one b4 instruction as text.  nib(a) gives nibble a of memory or -1; the
   value is where the next one starts; *num is a number that was in it, *isnum
   is 1 for a plain number, 2 for the call of an address */
unsigned dis(unsigned a, int (*nib)(unsigned), char *out, unsigned *num, int *isnum);
