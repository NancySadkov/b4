/* sh -- command interpreter */
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "cmd.h"

#define Q 0200                          /* the character was quoted */
#define NBUF 8192
#define NARG 1000

static char at[3] = "@ ";
static int shargc;
static char **shargv, *param, inbuf[512];
static int inp, einp;
static char parbuf[NBUF], bin[NBUF + 8], *av[NARG + 3], *infile, *outfile;
static char **parp = av + 1;
static int glflag, escape, over;

static int raw(void)
{
    if (inp == einp) {
        /* a file is read by blocks, but the place in it is kept right,
           for goto, exit and commands that read the same file */
        inp = 0;
        einp = read(0, inbuf, at[0] ? sizeof inbuf : 1);
        if (einp <= 0)
            exit(0);
    }
    return inbuf[inp++] & 0377;
}

static int get(void)
{
    int c, n;
    for (;;) {
        if (param) {
            if ((c = *param++ & 0177))
                return c;
            param = 0;
            continue;
        }
        c = raw() & 0177;
        if (escape) {
            escape = 0;
            return c | Q;
        }
        if (c == '\\') {
            escape = 1;
            continue;
        }
        if (c != '$')
            return c;
        c = raw();
        n = c - '0';
        if (n < 0 || n > 9) {           /* $ alone is itself */
            if (c != '$') inp--;
            return '$' | Q;
        }
        if (n + 1 < shargc)
            param = shargv[n + 1];
    }
}

static int delim(int c) { return c == '\n' || c == '&' || c == ';'; }

static void fail(char *s)
{
    say(s);
    lseek(0, 0, 2);
}

static void newproc(void)
{
    int f;
    struct stat st;

    if (infile) {
        close(0);
        if (!*infile || open(infile, 0) < 0) {
            say("Input file\n");
            _exit(1);
        }
    }
    if (outfile) {
        f = -1;
        if (*outfile == '>') {
            outfile++;
            f = open(outfile, 1);
        }
        if (f < 0)
            f = creat(outfile, 017);
        if (f < 0) {
            say("Output file\n");
            _exit(1);
        }
        close(f);
        close(1);
        open(outfile, 1);
        lseek(1, 0, 2);
    }
    if (glflag) {
        parp[-1] = "/etc/glob";
        execv("/etc/glob", parp - 1);
        say("No command\n");
        _exit(1);
    }
    strcpy(bin, "/bin/");
    strcat(bin, parp[0]);
    execv(parp[0], parp);
    if (stat(parp[0], &st) == 0 && !(st.st_mode & S_DIR) && st.st_mode & S_EXEC) {
        parp[-1] = "/bin/sh";           /* executable but no program */
        execv("/bin/sh", parp - 1);
    }
    execv(bin, parp);
    strcpy(bin, "/usr/bin/");
    strcat(bin, parp[0]);
    execv(bin, parp);
    if (stat(bin, &st) < 0) {
        strcpy(bin, "/bin/");
        strcat(bin, parp[0]);
    }
    if (stat(bin, &st) == 0) {
        parp[-1] = "/bin/sh";           /* so it must be a command file */
        parp[0] = bin;
        execv("/bin/sh", parp - 1);
    }
    say("No command\n");
    _exit(1);
}

/* 0: nothing to wait for; else the process */
static int docom(int n)
{
    int p;
    if (!n)
        return 0;
    if (!strcmp(parp[0], "chdir")) {
        if (n != 2)
            fail("Arg count\n");
        else if (chdir(parp[1]) < 0)
            fail("Bad directory\n");
        return 0;
    }
    if (!strcmp(parp[0], "login") && !infile && !outfile)
        execv("/bin/login", parp);
    if ((p = fork()) < 0) {
        fail("Try again\n");
        return 0;
    }
    if (!p)
        newproc();
    return p;
}

int main(int argc, char **argv)
{
    int c, n, p, q, st;
    char *r, **into;

    shargc = argc, shargv = argv;
    if (argc && argv[0][0] == '-')
        intr(0), quit(0);
    if (!getuid())
        at[0] = '#';
    if (argc > 1) {
        close(0);
        if (open(argv[1], 0) != 0) {
            say("Input not found\n");
            return 1;
        }
        at[0] = 0;
    }
    if (!isatty(0))
        at[0] = 0;
    c = '\n';
newline:
    if (at[0] && c == '\n')
        write(1, at, 2);
    r = parbuf, n = 0, over = 0;
    infile = outfile = 0;
    glflag = 0;
    for (;;) {
        do
            c = get();
        while (c == ' ' || c == '\t' || c == ('\n' | Q));
        if (delim(c))
            break;
        into = &parp[n];
        if (c == '<' || c == '>') {
            into = c == '<' ? &infile : &outfile;
            *into = r;
            c = get();
            if (c == ' ') {             /* the name may be apart */
                while (c == ' ') c = get();
            }
        } else {
            if (n == NARG) over = 1; else n++;
            *into = r;
        }
        while (c != ' ' && c != '\t' && c != ('\n' | Q) && !delim(c)) {
            if (into != &infile && into != &outfile
                && (c == '*' || c == '?' || c == '['))
                glflag++;
            if (c == '\'' || c == '"') {
                q = c;
                while ((c = get()) != q) {
                    if (c == '\n') {
                        fail("\" imbalance\n");
                        goto newline;
                    }
                    /* glob must take these as they are */
                    if (strchr("*?[", c & 0177)) c |= Q;
                    if (r < parbuf + NBUF - 1) *r++ = c; else over = 1;
                }
            } else if (r < parbuf + NBUF - 1)
                *r++ = c;
            else
                over = 1;
            c = get();
        }
        if (r < parbuf + NBUF - 1) *r++ = 0; else over = 1;
        if (delim(c))
            break;
    }
    parp[n] = 0;
    if (over) {
        parbuf[NBUF - 1] = 0;
        fail("Too many characters\n");
        goto newline;
    }
    if (!glflag)
        for (q = 0, st = r - parbuf; q < st; q++)
            parbuf[q] &= 0177;
    else
        for (q = 0, st = r - parbuf; q < st; q++)
            if (parbuf[q] & Q && !strchr("*?[", parbuf[q] & 0177))
                parbuf[q] &= 0177;
    p = docom(n);
    if (c == '&' || !p)
        goto newline;
    while ((q = wait(&st)) != p)
        if (q < 0)
            goto newline;
    if (st & 0200 && st != 0200)
        say(st == 0201 ? "Bad system call -- Core dumped\n"
            : st == 0202 ? "Memory fault -- Core dumped\n"
            : st == 0203 ? "Illegal instruction -- Core dumped\n"
            : st == 0204 ? "Stack fault -- Core dumped\n"
            : st == 0205 ? "Division by zero -- Core dumped\n"
            : "Terminated\n");
    goto newline;
}
