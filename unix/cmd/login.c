/* login -- login [name [password]] */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sgtty.h>
#include <time.h>
#include <sys/stat.h>
#include "cmd.h"

static struct { char name[8]; char tty, pad; short p2; unsigned time; } ut;

static void getline1(char *p, int n)
{
    char c;
    int i = 0;
    for (;;) {
        if (read(0, &c, 1) != 1)
            exit(1);
        if (c == '\n')
            break;
        if (i < n - 1)
            p[i++] = c;
    }
    p[i] = 0;
}

int main(int argc, char **argv)
{
    char name[33] = "", pw[33] = "", tty[10], sh[64], buf[512];
    struct pwd *p = 0;
    struct stat st;
    int f, n, given = argc > 2;

    quit(0);
    intr(0);
    if (argc > 1) strncpy(name, argv[1], 32);
    if (argc > 2) strncpy(pw, argv[2], 32);
    for (;; *name = *pw = 0, given = 0) {
        if (!*name) {
            say("Name: ");
            getline1(name, sizeof name);
            if (!*name)
                continue;
        }
        p = getpwnam(name);
        if (p && !*p->pw)
            break;
        if (!given) {
            int m[3];
            say("Password: ");
            gtty(0, m);
            m[2] &= ~ECHO;
            stty(0, m);
            getline1(pw, sizeof pw);
            m[2] |= ECHO;
            stty(0, m);
            say("\n");
        }
        if (p && !strcmp(crypt(pw), p->pw))
            break;
        say("Login incorrect\n");
    }
    strcpy(tty, "/dev/ttyx");
    tty[8] = ttyn(0);
    if (tty[8] != 'x') {
        chown(tty, p->uid);
        strncpy(ut.name, p->name, 8);
        ut.tty = tty[8];
        ut.time = __time();
        if ((f = open("/tmp/utmp", 1)) >= 0) {
            lseek(f, (tty[8] - '0') * 16, 0);
            write(f, &ut, 16);
            close(f);
        }
        if ((f = open("/tmp/wtmp", 1)) >= 0) {
            lseek(f, 0, 2);
            write(f, &ut, 16);
            close(f);
        }
    }
    if (chdir(p->dir) < 0) {
        say("No directory\n");
        chdir("/");
    }
    if ((f = open("/etc/motd", 0)) >= 0) {
        while ((n = read(f, buf, sizeof buf)) > 0)
            write(1, buf, n);
        close(f);
    }
    if (stat("mailbox", &st) == 0 && st_length(&st))
        say("You have mail\n");
    strcpy(sh, *p->shell ? p->shell : "/bin/sh");
    setuid(p->uid);
    execl(sh, "-", 0);
    say("No Shell\n");
    return 1;
}
