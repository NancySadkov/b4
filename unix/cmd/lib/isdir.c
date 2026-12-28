#include <sys/stat.h>
#include "cmd.h"

int isdir(const char *s)
{
    struct stat st;
    return stat(s, &st) == 0 && st.st_mode & S_DIR;
}
