/* the variables that several functions of the library share */
#include <stdio.h>

FILE __stderr = { 0, 0, 0, 0, 2 | 010 | 0400, 2, 0 };           /* see stdio.c for the flags */
FILE __stdout = { 0, 0, 0, 0, 2 | 0400, 1, &__stderr };
FILE __stdin = { 0, 0, 0, 0, 1 | 0400, 0, &__stdout };
FILE *__files = &__stdin;
void (*__stdioexit)(void);
int (*__dtoafn)(double *, int, int, int, char *);
char **environ;
void (*__atexit[32])(void);
int __natexit;
unsigned __seed = 1;
