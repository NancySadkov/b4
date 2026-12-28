/* su -- become the super-user: su [password] */
#include <string.h>
#include <unistd.h>
#include <sgtty.h>
#include "cmd.h"
int main(int argc, char **argv)
{
    struct pwd *p = getpwnam("root");
    char b[64], *s = b;
    int m[3], n, tty;
    if (!p) { say("Sorry\n"); return 1; }
    if (*p->pw && getuid()) {
        if (argc > 1) s = argv[1];
        else {
            say("Password: ");
            if ((tty = gtty(0, m) == 0)) m[2] &= ~ECHO, stty(0, m);
            n = read(0, b, 63);
            if (tty) m[2] |= ECHO, stty(0, m), say("\n");
            b[n > 0 ? n : 0] = 0;
            b[strcspn(b, "\n")] = 0;
        }
        if (strcmp(crypt(s), p->pw)) { say("Sorry\n"); return 1; }
    }
    if (setuid(0) < 0) { say("Sorry\n"); return 1; }
    execl("/bin/sh", "-", 0);
    say("No Shell\n");
    return 1;
}
