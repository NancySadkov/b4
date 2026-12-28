/* what the commands share; cmdlib.c */
struct pwd { char name[33], pw[33], dir[65], shell[65]; int uid; };
struct pwd *getpwnam(const char *);
char *crypt(const char *);
int ttyn(int fd);                   /* '0'-'8', or 'x' if it is no terminal */
void say(const char *);             /* write a string, no buffer */
int uidof(const char *);            /* number or name in /etc/uids, or -1 */
char *uidname(int);                 /* the other way, 0 if there is none */
int octal(const char *);            /* or -1 */
char *lastname(char *);             /* what follows the last / */
int call(char *file, char **av);    /* run it and wait; its status */
int copyfd(int from, int to);       /* 0 if all went well */
char *pathcat(char *to, int n, const char *dir, const char *name); /* 0: too long */
int isdir(const char *);
/* an object: executable or relocatable; obj.c */
struct sym { char *name; int type; unsigned value; };  /* U A T D B, lower case local */
struct obj { int rel; unsigned text, data, bss, base; struct sym *sym; int nsym; };
int readobj(const unsigned char *b, int len, struct obj *);    /* 0, or -1 */
unsigned char *readfile(const char *, int *len);               /* 0 if it fails */
/* go through the objects of a file, archive or not */
int eachobj(char *file, void (*f)(char *name, struct obj *));
