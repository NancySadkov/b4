#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

/* the i-nodes: 1 is the console, 14 to 21 the lines 0 to 7 */
int ttyn(int fd)
{
    struct stat st;
    if (fstat(fd, &st) < 0) return 'x';
    if (st.st_ino == 1) return '8';
    if (st.st_ino >= 14 && st.st_ino <= 21) return '0' + st.st_ino - 14;
    return 'x';
}
