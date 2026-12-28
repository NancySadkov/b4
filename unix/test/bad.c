#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
static unsigned sd = 1;
static unsigned rn(void) { sd = sd * 1103515245 + 12345; return sd >> 8; }
int rec(int n) { char b[1000]; b[n % 1000] = n; return rec(n + 1) + b[0]; }
int main(int c, char **v)
{
    int k = atoi(v[1]), i, n = c > 2 ? atoi(v[2]) : 0;
    volatile int z = 0;
    switch (k) {
    case 1: *(int *)0 = 1; break;
    case 2: ((void (*)())0x2000)(); break;
    case 3: ((void (*)())0x7ffffff0)(); break;
    case 4: rec(0); break;
    case 5: printf("%d\n", 5 / z); break;
    case 6: asm("90."); break;
    case 7: asm("92."); break;
    case 8: asm("7 91."); break;
    case 9: asm("4096 96."); break;
    case 10: asm("0 0 97."); break;
    case 11: asm("4096 95."); break;
    case 12: asm("1 1 94."); break;
    case 13: asm("[!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!]"); break;
    case 14: for (;;) asm("1"); break;
    case 15: asm("999."); break;
    case 16: memset((void *)0x100000, 0xff, 0x100000); break;
    case 17: { char *p = malloc(4000); sd = n; for (i = 0; i < 4000; i++) p[i] = rn(); ((void (*)())p)(); } break;
    case 18: for (i = 0; fork() > 0; i++) ; if (i) printf("%d forks\n", i), exit(0); sleep(1); break;
    case 19: for (i = 0; sbrk(100000) != (void *)-1; i++) ; printf("%d00 KB\n", i); break;
    case 20: { char b[512]; int f = creat("big", 017); for (i = 0; (n = write(f, b, 512)) == 512; i++) ; printf("wrote %d blocks\n", i); unlink("big"); } break;
    case 21: { char nm[20]; for (i = 0; ; i++) { int f; sprintf(nm, "x%d", i); if ((f = creat(nm, 017)) < 0) break; close(f); } printf("made %d files\n", i); while (i-- > 0) { sprintf(nm, "x%d", i); unlink(nm); } } break;
    case 22: write(1, (char *)0x7fffff00, 100); write(1, (char *)4096, 100); read(0, (char *)4096, 10); open((char *)-1, 0); execv((char *)12, (char **)13); printf("lived\n"); break;
    case 23: for (;;) if (open("/bin/sh", 0) < 0) break; printf("files used up\n"); break;
    case 24: asm("1 91. 0 82."); break;
    case 25: asm("0 81. 12 80."); break;
    }
    printf("survived %d\n", k);
    return 0;
}
