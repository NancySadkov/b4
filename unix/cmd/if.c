/* if -- if expr command [args]
   -r file, -w file, -c file, a = b, a != b, ! e, e -a e, e -o e, ( e ) */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include "cmd.h"

static char **av;
static char *next(void) { return *av ? *av++ : 0; }
static int is(char *s) { if (*av && !strcmp(*av, s)) { av++; return 1; } return 0; }

static void bad(void)
{
    say("if error\n");
    lseek(0, 0, 2);
    exit(1);
}

static int expr(void);
static int e3(void)
{
    char *a, *b;
    int f;
    if (is("!")) return !e3();
    if (is("(")) {
        f = expr();
        if (!is(")")) bad();
        return f;
    }
    if (!(a = next())) bad();
    if (a[0] == '-' && strchr("rwc", a[1]) && a[1] && !a[2]
        && !(av[0] && (!strcmp(av[0], "=") || !strcmp(av[0], "!=")))) {
        if (!(b = next())) bad();
        if (a[1] == 'c') {
            if ((f = open(b, 0)) >= 0) close(f);
            else if ((f = creat(b, 017)) >= 0) close(f), unlink(b);
            return f >= 0;
        }
        if ((f = open(b, a[1] == 'w')) < 0) return 0;
        close(f);
        return 1;
    }
    f = is("=") ? 1 : is("!=") ? 0 : -1;
    if (f < 0 || !(b = next())) bad();
    return !strcmp(a, b) == f;
}
static int e1(void) { int p = e3(); if (is("-a")) p &= e1(); return p; }
static int expr(void) { int p = e1(); if (is("-o")) p |= expr(); return p; }

int main(int argc, char **argv)
{
    char b[300];
    if (argc < 2) return 0;
    av = argv + 1;
    if (!expr() || !*av) return 0;
    execv(*av, av);
    if (pathcat(b, sizeof b, "/bin", *av)) execv(b, av);
    if (pathcat(b, sizeof b, "/usr/bin", *av)) execv(b, av);
    say("no command\n");
    lseek(0, 0, 2);
    return 1;
}
