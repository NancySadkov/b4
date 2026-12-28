/* tty -- name of the typewriter */
#include <unistd.h>
#include "cmd.h"
int main()
{
    char b[6] = "ttyx\n";
    b[3] = ttyn(0);
    say(b);
    return b[3] == 'x';
}
