/* ops.c -- the operators that b4 has no opcode for, written in b4.
   The texts are in b4isa.h.  crt0 (in the kernel, low.s) calls __ops before
   anything else; it runs through the definitions, which enter them in the
   table, and from then on `.eq' and the others can be called. */
#include "b4isa.h"

asm("#bss #align 4 __optab:: #space 1024 #text");     /* 8 * B4_NFUNC */
asm("__ops:: __optab .sft");
#define X(id, name, body) asm(#id ":" body ":");
B4_DEFS(X)
#undef X
asm("@");
