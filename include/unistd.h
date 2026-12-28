#ifndef _UNISTD_H
#define _UNISTD_H
#include <stddef.h>
int read(int, void *, unsigned);
int write(int, const void *, unsigned);
int close(int);
int lseek(int, int, int);
int link(const char *, const char *);
int unlink(const char *);
int access(const char *, int);
int chdir(const char *);
int makdir(const char *, int);
int chmod(const char *, int);
int chown(const char *, int);
int fork(void);
int wait(int *);
int execv(const char *, char **);
int execl(const char *, const char *, ...);
void _exit(int);
int brk(void *);
void *sbrk(int);
int setuid(int);
int getuid(void);
int stime(unsigned);
int mdate(const char *, unsigned);
int mount(const char *, const char *);
int umount(const char *);
int intr(void (*)());
int quit(void (*)());
int stty(int, int *);
int gtty(int, int *);
int isatty(int);
unsigned sleep(unsigned);
char *getcwd(char *, size_t);
#define R_OK 4
#endif
