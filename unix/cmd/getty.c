/* getty -- set up a typewriter, read the name and call login */
#include <unistd.h>
#include <string.h>
#include <sgtty.h>

int main()
{
    int m[3], n;
    char c, name[33];

    quit(0);
    intr(0);
    for (;;) {
        m[0] = m[1] = 0, m[2] = ECHO | CRMOD | XTABS;
        stty(0, m);
        write(1, "\nlogin: ", 8);
        for (n = 0; ; ) {
            if (read(0, &c, 1) != 1)
                return 0;
            if (c == '\n')
                break;
            if (n < 32)
                name[n++] = c;
        }
        name[n] = 0;
        if (!n)
            continue;
        execl("/bin/login", "login", name, 0);
        return 1;
    }
}
