/* maki -- make the initialization tape: what one needs to get a system
   going, written with tap on tape 0 and read back */
#include <stdio.h>
#include "cmd.h"
int main()
{
    static char *w[] = { "tap", "c0r", "/usr/sys/unix", "/etc/init", "/etc/getty", "/etc/glob", "/etc/passwd",
        "/etc/uids", "/etc/std0", "/bin/sh", "/bin/login", "/bin/ls", "/bin/cp", "/bin/mkdir", 0 };
    static char *t[] = { "tap", "t0v", 0 };
    if (call("/bin/tap", w) || call("/bin/tap", t)) { printf("error in copy\n"); return 1; }
    return 0;
}
