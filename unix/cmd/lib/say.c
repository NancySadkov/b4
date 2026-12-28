#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "cmd.h"

void say(const char *s) { write(1, s, strlen(s)); }
