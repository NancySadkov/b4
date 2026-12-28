; system calls: the number goes on the data stack, the arguments are
; those of the C function around it, at A+12.  On an error the carry is
; set, R0 is -1 and R1 tells why.
_exit::   0 .ent  1 .sys
fork::    0 .ent  2 .sys .gcf [cerror.jmp] @
read::    0 .ent  3 .sys .gcf [cerror.jmp] @
write::   0 .ent  4 .sys .gcf [cerror.jmp] @
__open::  0 .ent  5 .sys .gcf [cerror.jmp] @
close::   0 .ent  6 .sys .gcf [cerror.jmp] @
wait::    0 .ent  7 .sys .gcf [cerror.jmp]
          ?12+.ldw [waitst.jmp] @
waitst::  .g1 ?12+.ldw .stw @
creat::   0 .ent  8 .sys .gcf [cerror.jmp] @
link::    0 .ent  9 .sys .gcf [cerror.jmp] @
unlink::  0 .ent 10 .sys .gcf [cerror.jmp] @
execv::   0 .ent 11 .sys .gcf [cerror.jmp] @
chdir::   0 .ent 12 .sys .gcf [cerror.jmp] @
__time::  0 .ent 13 .sys @
makdir::  0 .ent 14 .sys .gcf [cerror.jmp] @
chmod::   0 .ent 15 .sys .gcf [cerror.jmp] @
chown::   0 .ent 16 .sys .gcf [cerror.jmp] @
brk::     0 .ent 17 .sys .gcf [cerror.jmp] @
stat::    0 .ent 18 .sys .gcf [cerror.jmp] @
lseek::   0 .ent 19 .sys .gcf [cerror.jmp] @
tell::    0 .ent 20 .sys .gcf [cerror.jmp] @
mount::   0 .ent 21 .sys .gcf [cerror.jmp] @
umount::  0 .ent 22 .sys .gcf [cerror.jmp] @
setuid::  0 .ent 23 .sys .gcf [cerror.jmp] @
getuid::  0 .ent 24 .sys @
stime::   0 .ent 25 .sys .gcf [cerror.jmp] @
__quit::  0 .ent 26 .sys .gcf [cerror.jmp] @
__intr::  0 .ent 27 .sys .gcf [cerror.jmp] @
fstat::   0 .ent 28 .sys .gcf [cerror.jmp] @
mdate::   0 .ent 30 .sys .gcf [cerror.jmp] @
stty::    0 .ent 31 .sys .gcf [cerror.jmp] @
gtty::    0 .ent 32 .sys .gcf [cerror.jmp] @
cerror::  .g1 errno .stw @

; the kernel comes here for an interrupt or quit, with all it has to
; restore at S; call 34 gives it back
__intrtr::  __intrfn .ldw .  34 .sys
__quittr::  __quitfn .ldw .  34 .sys

; int setjmp(jmp_buf), void longjmp(jmp_buf, int): the frame that `@' is
; about to pop, and where it was
setjmp::
  .gsp 12+.ldw .s1  .g1 .gsp 12 .mcpy  .gsp .g1 12+ .stw  0 .s0 @
longjmp::
  .gsp 12+.ldw .s1  .gsp 16+.ldw .s0  .g0 0 .eq .g0 + .s0
  .g1 12+.ldw .ssp  .gsp .g1 12 .mcpy @

; void *alloca(unsigned): move our frame down, the caller then finds
; its stack pointer below the new space
alloca::
  .gsp 12+.ldw 7+ 8 0- .and .gsp - .s1
  .g1 .gsp 12 .mcpy  .g1 16+ .s0  .g1 .ssp @

memmove::
memcpy::
  0 .ent ?12+.ldw ?16+.ldw ?20+.ldw .mcpy ?12+.ldw .s0 @
memset::
  0 .ent ?12+.ldw ?16+.ldw ?20+.ldw .mset ?12+.ldw .s0 @
#bss #align 4
errno:: #space 4
__intrfn:: #space 4
__quitfn:: #space 4
