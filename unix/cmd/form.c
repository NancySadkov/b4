/* form -- form letters: form [letter [arg ...]]
   The text is taken from the associative memory form.am, under the name
   of the letter, and goes to forma (formb ...).  In it [1] to [9] are the
   arguments, [0] the date, [name] the text of that name; what is unknown
   is asked for, and kept.  {name} is asked for once, and not kept.
   An empty line ends an answer.  \ takes the next character as it is. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "form.h"

static FILE *out;
static char *arg[10];
static struct item *curly;
static int depth;

static char *ask(char *nm)
{
    int c, n = 0, m = 64;
    char *b = malloc(m);
    printf("[%s]: ", nm);
    fflush(stdout);
    for (;;) {
        if ((c = getchar()) < 0) break;
        if (c == '\n') { if ((c = getchar()) == '\n' || c < 0) break; if (n + 3 > m) b = realloc(b, m *= 2); b[n++] = '\n'; }
        if (n + 3 > m) b = realloc(b, m *= 2);
        if (!b) exit(1);
        b[n++] = c;
    }
    b[n] = 0;
    return b;
}

static void scan(char *s)
{
    char nm[64], *q, *t;
    int n, c;
    if (++depth > 20) { printf("storage overflow\n"); exit(1); }
    for (; *s; s++) {
        if (*s == '\\' && s[1]) { putc(*++s, out); continue; }
        if (*s != '[' && *s != '{') { putc(*s, out); continue; }
        c = *s == '[' ? ']' : '}';
        for (q = s + 1, n = 0; *q && *q != c; q++) if (n < 63) nm[n++] = *q;
        nm[n] = 0;
        if (!*q) { putc(*s, out); continue; }
        if (n == 1 && nm[0] >= '0' && nm[0] <= '9') {
            if (!arg[nm[0] - '0']) arg[nm[0] - '0'] = ask(nm);
            t = arg[nm[0] - '0'];
        } else if (!(t = find(curly, nm)) && !(t = find(mem, nm))) {
            t = ask(nm);
            if (c == '}') add(&curly, nm, t);
            else { add(&mem, nm, t); save(); }
        }
        scan(t);
        s = q;
    }
    depth--;
}

int main(int argc, char **argv)
{
    static char of[] = "forma", d[64];
    static char *mo[] = { "January", "February", "March", "April", "May", "June", "July", "August",
        "September", "October", "November", "December" };
    struct stat s;
    char *l = argc > 1 ? argv[1] : "letter", *t;
    time_t now;
    int i;
    load();
    for (; stat(of, &s) == 0; of[4]++) if (of[4] == 'z') { printf("cannot open output file\n"); return 1; }
    time(&now);
    sprintf(d, "%s %d, 19%d", mo[localtime(&now)->tm_mon], localtime(&now)->tm_mday, localtime(&now)->tm_year);
    arg[0] = d;
    for (i = 2; i < argc && i < 11; i++) arg[i - 1] = argv[i];
    if (!(t = find(mem, l))) { t = ask(l); add(&mem, l, t); save(); }
    if (!(out = fopen(of, "w"))) { printf("cannot open output file\n"); return 1; }
    scan(t);
    putc('\n', out);
    fclose(out);
    printf("%s\n", of);
    return 0;
}
