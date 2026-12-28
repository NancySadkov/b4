/* echo -- type the arguments */
#include <stdio.h>
int main(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; i++) fputs(argv[i], stdout), putchar(i < argc - 1 ? ' ' : '\n');
    if (argc < 2) putchar('\n');
    return 0;
}
