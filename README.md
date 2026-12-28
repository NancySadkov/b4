# b4
 4-bit opcode VM without jump addresses

Compile and run:
```
cc b4.c -o b4 && ./b4.exe "'Hello, World!'.say"
```

Features:
1. succinct yet readable assembly syntax
2. tiny bytecode sizes.
3. arbitrarily long BCD integers.
4. functions.
5. fast.

The ideas is to replace the `jmp address` instruciton with four opcodes 
```
  < > [ ]
```

These are used for both looping, branching and jumping, allowing for high-level looking constructs like
```
  Value [ CodeIfTrue 0<] CodeIfFalse>  ; If/Else
  Count=?[?.top]                       ; Loop `Count` times, printing counter
```

The destinations for these `[` and `]` are resolved when they are encountered.

As a result, instructions become smaller in size (we don't read immediate unless we need it). It also means we can easily stitch the chunks of compiled code, without doing relocation:
```
Expression = "Value [" + CodeIfTrue + "0<] CodeIfFalse>"`
```

To speed things a bit, we cache targets for the recently taken jumps.

If you want a computed jump, then just define a function.
```
1000:'A'.say:
1001:'B'.say:
1002:'C'.say:
computed_jump:1000+.:   ; add 1000 to the argument and call it
1.computed_jump         ; says B
```

see b4.c for more info.


Bytecode sizes of typical operations
```
  ?-                   ; negate (1 bytes)
  [??<]1>              ; not (4 bytes)
  not:[?@]1:           ; define `not` as a function (6 bytes)
  ?4=1[top.1+]         ; loop from 0 to 4, printing the count (8 bytes)
  1000000000=?[]       ; loop a billion times (8 bytes)
  %[.top=]             ; print 0 terminated string's bytes (5 bytes)
  1[1=]                ; endless loop (4 bytes)
  bool:[1@]?:          ; returns 1 if integer is not 0, or 0 (3 bytes)
  and:[[1@]?@]!?:      ; logical and (8 bytes)
  or:[!1@][1@]?:       ; logical or (9 bytes)
```


C and Unix on b4
----------------
The repository also has a C compiler for b4, and the first edition of Unix (1971) running on it.
`make` builds it all; it needs a C compiler (gcc), make and a shell (w64devkit has them for Windows). `make run`, or
```
b4emu.exe root.dsk usr.dsk
```
starts Unix. Log in as `root`, there is no password. Ctrl-e stops the machine, ctrl-c is the interrupt key, ctrl-d ends a file.
As in 1971, `#` erases a character, `@` erases the line (type `\#` and `\@` to get them), the directory is changed with `chdir`,
and there are no pipes. Both disks are written to: `make` makes new ones when something in them has changed, so keep copies of your work.

| | |
|-|-|
| `emu/b4emu.c` | the machine: b4 with words of 32 bits, memory, interrupts, two disks, tapes, a terminal. `b4emu -u prog` runs one program without Unix |
| `emu/b4isa.h` | the functions of the machine (memory, stack, bits, division, floating point, devices), and the operators defined in b4 |
| `tcc/` | [tcc](https://bellard.org/tcc/) with b4 as its target: `b4-gen.c`, `b4-link.c`, `b4-asm.c` (LGPL, see `tcc/COPYING`) |
| `lib/`, `include/` | the C library, one object for each function; `lib/ops.c` defines the operators |
| `unix/kernel/` | the kernel, u0 to u8 as in the listing of [unix-v1](https://github.com/jserv/unix-v1), rewritten in C |
| `unix/cmd/`, `unix/fort/` | the commands, rewritten in C; Fortran |
| `unix/root.pro`, `unix/mkusr.sh` | what is on the disks |
| `unix/test/` | `make test` types these at Unix and compares the answers |

Operators that b4 has no opcode for are functions, as in the examples above. Where they can be put together from others
they are written in b4 (`B4_DEFS` in `emu/b4isa.h`), defined once in each program with `:` and called from then on:
```
  not:[?@]1:                    ; 100
  eq:-[?@]1:                    ; a b -- a==b
  ult:.subc!.gcf:               ; a b -- a<b, unsigned
  lt:2147483648+,2147483648+.ugt:
  l0:-.ldw.s0:                  ; `n ? .l0' loads the local variable n
```
The emulator knows these texts and takes a short cut when a definition is just that; `b4emu -c` does not, and calls them all
as a real b4 would. `EMUFLAGS=-c make test` runs the tests like this; then two of them differ in where a program that crashes is found.

The PDP-11 programs were assembly language and cannot run on b4, so the kernel and the commands are new code that follows the originals.
What is not as it was:
* Programs are 32 bit and have up to 32 MB; a file still has at most 1 MB and a name 8 characters.
* `cc` is tcc, so the language is today's C, not B. `as` takes b4 assembly language, and `fc` goes through C.
* `/usr/src` has the source of everything, and it can be compiled there: `tcc` in `/usr/src/tcc` gives the same `/bin/tcc`,
  and the kernel the same `/usr/sys/unix`. `make fixpoint` does the first from outside.
* `b4.c` has `st[sp++] = st[--sp] + st[--sp]`, which C leaves undefined; tcc, also on a PC, and gcc do not agree on it.
  The copy on the disk (`/bin/b4`) does it in two steps.
* The lines tty0 to tty7 and the line printer are not connected.
