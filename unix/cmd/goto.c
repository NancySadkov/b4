/* goto -- goto label: go on behind the line ": label" */
#include <string.h>
#include <unistd.h>
#include "cmd.h"

static int offset;
static int get(void)
{
    static char b[512];
    static int n, i;
    if (i == n) {
        i = 0;
        if ((n = read(0, b, sizeof b)) <= 0) return n = 0;
    }
    offset++;
    return b[i++];
}

int main(int argc, char **argv)
{
    int c, i, m[3];
    char l[64];

    if (gtty(0, m) >= 0 || argc <= 1) {
        say("goto error\n");
        lseek(0, 0, 2);
        return 1;
    }
    lseek(0, 0, 0);
    while ((c = get())) {
        if (c == ':') {
            while ((c = get()) == ' ' || c == '\t') ;
            for (i = 0; c && c != ' ' && c != '\n'; c = get())
                if (i < 63) l[i++] = c;
            l[i] = 0;
            if (!strcmp(l, argv[1])) {
                while (c && c != '\n') c = get();
                lseek(0, offset, 0);
                return 0;
            }
        }
        while (c && c != '\n') c = get();
    }
    say("label not found\n");
    return 1;
}
