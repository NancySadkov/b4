; low.s -- the part of the kernel that cannot be written in C

_start::
  983040 .ssp  .__ops
  .main

; every trap comes here, with the frame at S; what trap() returns is the
; frame to go back to
trapv::
  __optab .sft                  ; the operators are the kernel's own again
  .gsp .psh .trap .g0 .ssp .rti

kspl::     .gsp 12+ .ldw .spl .s0 @       ; int spl(int)
pwait::   .wai @                         ; void pwait(void)
kin::      .gsp 12+ .ldw .in .s0 @        ; int in(int port)
kout::     .gsp 12+ .ldw .gsp 16+ .ldw , .out @   ; void out(int port, int v)
ksvec::    .gsp 12+ .ldw .svec @
ksksp::    .gsp 12+ .ldw .sksp @
ksulim::   .gsp 12+ .ldw .gsp 16+ .ldw .sulim @
callon::  .gsp 12+ .ldw .gsp 16+ .ldw .ssp .     ; callon(fn, stack)
rtop::    .gsp 12+ .ldw .ssp .rti                ; rtop(frame): into user mode

setjmp::
  .gsp 12+ .ldw .s1  .g1 .gsp 12 .mcpy  .gsp .g1 12+ .stw  0 .s0 @
longjmp::
  .gsp 12+ .ldw .s1  .gsp 16+ .ldw .s0
  .g1 12+ .ldw .ssp  .gsp .g1 12 .mcpy @

memmove::
memcpy::
  0 .ent ?12+ .ldw ?16+ .ldw ?20+ .ldw .mcpy ?12+ .ldw .s0 @
memset::
  0 .ent ?12+ .ldw ?16+ .ldw ?20+ .ldw .mset ?12+ .ldw .s0 @

; the first process: sys exec; "/etc/init"
icode::   0 .ent 11 .sys 1 .sys
eicode::
