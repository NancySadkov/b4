/* init -- process control initialization */
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>

static char itab[] = "8";               /* a getty for each /dev/ttyx here */
static int pid[8];
static struct { char name[8]; char tty, pad; short p2; unsigned time; } zero;

static void single(void)
{
    for (;;) {
        int i;
        for (i = 0; i < 10; i++)
            close(i);
        if (open("/dev/tty", 0) == 0 && open("/dev/tty", 1) == 1) {
            open("/dev/tty", 1);        /* 2, for programs that know stderr */
            execl("/bin/sh", "-", 0);
        }
        sleep(1);
    }
}

static void wtmp(int c)
{
    int f = open("/tmp/wtmp", 1);
    zero.tty = c;
    zero.time = __time();
    if (f < 0)
        return;
    lseek(f, 0, 2);
    write(f, &zero, 16);
    close(f);
}

static int dfork(int c)
{
    int p;
    char tty[10];
    while ((p = fork()) < 0)
        sleep(1);
    if (p)
        return p;
    strcpy(tty, "/dev/ttyx");
    tty[8] = c;
    quit(0);
    intr(0);
    chown(tty, 0);
    chmod(tty, 015);
    if (open(tty, 0) != 0 || open(tty, 1) != 1)
        single();
    open(tty, 1);
    execl("/etc/getty", "getty", 0);
    _exit(1);
    return 0;
}

int main()
{
    int i, p, f;
    static char tap[] = "/dev/tap0";

    intr(0);
    quit(0);
    /* the console switches at 73700: a shell for the single user */
    f = open("/dev/mem", 0);
    if (f >= 0) {
        int sw = 0;
        lseek(f, 0x3fc, 0);
        read(f, &sw, 4);
        close(f);
        if (sw == 073700)
            single();
    }
    for (; tap[8] < '8'; tap[8]++)
        chmod(tap, 017);
    mount("/dev/rk0", "/usr");
    close(creat("/tmp/utmp", 016));
    wtmp('x');
    for (i = 0; itab[i]; i++)
        pid[i] = dfork(itab[i]);
    for (;;) {
        p = wait(&f);
        for (i = 0; itab[i]; i++)
            if (pid[i] == p) {
                memset(&zero, 0, sizeof zero);
                if ((f = open("/tmp/utmp", 1)) >= 0) {
                    lseek(f, (itab[i] - '0') * 16, 0);
                    write(f, &zero, 16);
                    close(f);
                }
                wtmp(itab[i]);
                pid[i] = dfork(itab[i]);
            }
    }
}
