# b4: emulator, C compiler, unix.  Needs a C compiler, make and a shell.
#   make           the emulator, the compiler, the libraries and the disks
#   make run       start unix
#   make fixpoint  let the compiler compile itself on b4, twice, and compare
#   make test      run the commands in unix and compare what they print
#   make clean
CC = gcc
CFLAGS = -O2
ifeq ($(OS),Windows_NT)
E = .exe
else
HERE = -DCONFIG_TCCDIR='"$(CURDIR)"'
endif
B4CC = ./b4-tcc$(E)
TCCSRC = $(wildcard tcc/*.c tcc/*.h tcc/include/*.h) emu/b4isa.h
# one object: these; one object for each function, so that a program gets
# only what it calls: those
LIBC = ops data init malloc strtod printf dtoa assert
LIBF = string ctype stdlib math time unistd stdio llong
LIBO = $(LIBC:%=build/lib/%.o) build/lib/sys.o

all: b4emu$(E) b4-tcc$(E) lib/libc.a lib/crt0.o root.dsk usr.dsk

b4emu$(E): emu/b4emu.c emu/b4isa.h
	$(CC) $(CFLAGS) -o $@ emu/b4emu.c

build/c2str$(E): tcc/conftest.c
	@mkdir -p build
	$(CC) -DC2STR -o $@ tcc/conftest.c

tcc/tccdefs_.h: build/c2str$(E) tcc/include/tccdefs.h
	build/c2str$(E) tcc/include/tccdefs.h $@

b4-tcc$(E): $(TCCSRC) tcc/tccdefs_.h
	$(CC) $(CFLAGS) $(HERE) -Itcc -Iemu -o $@ tcc/tcc.c

build/lib/%.o: lib/%.c emu/b4isa.h b4-tcc$(E)
	@mkdir -p build/lib
	$(B4CC) -Iemu -c -o $@ $<
build/lib/%.o: lib/%.s b4-tcc$(E)
	@mkdir -p build/lib
	$(B4CC) -c -o $@ $<
lib/crt0.o: lib/crt0.s b4-tcc$(E)
	$(B4CC) -c -o $@ $<
build/lib/split: lib/split.awk $(LIBF:%=lib/%.c) $(wildcard include/*.h) b4-tcc$(E)
	rm -rf build/lib/f; mkdir -p build/lib/f
	for i in $(LIBF); do awk -v dir=build/lib/f -f lib/split.awk lib/$$i.c || exit 1; done
	cd build/lib/f && ../../../b4-tcc$(E) -c *.c
	touch $@
lib/libc.a: $(LIBO) build/lib/split
	rm -f $@
	$(B4CC) -ar rcs $@ $(LIBO) build/lib/f/*.o

# unix
LIBS = lib/libc.a lib/crt0.o
KSRC = $(wildcard unix/kernel/*.[cs])
KOBJ := $(patsubst unix/kernel/%,build/kernel/%.o,$(basename $(KSRC)))
CLIB = $(patsubst unix/cmd/lib/%.c,build/cl/%.o,$(wildcard unix/cmd/lib/*.c))
CMDS = $(patsubst unix/cmd/%.c,build/cmd/%,$(wildcard unix/cmd/*.c))

build/kernel/%.o: unix/kernel/%.c unix/kernel/unix.h emu/b4isa.h b4-tcc$(E)
	@mkdir -p build/kernel
	$(B4CC) -Wall -Iemu -c -o $@ $<
build/kernel/%.o: unix/kernel/%.s b4-tcc$(E)
	@mkdir -p build/kernel
	$(B4CC) -c -o $@ $<
build/unix: $(KOBJ) build/lib/ops.o
	$(B4CC) -nostdlib -Wl,-Ttext=0x1000 -o $@ $(KOBJ) build/lib/ops.o

build/cl/%.o: unix/cmd/lib/%.c $(wildcard unix/cmd/lib/*.h) b4-tcc$(E)
	@mkdir -p build/cl
	$(B4CC) -Wall -Iemu -c -o $@ $<
build/cmdlib.a: $(CLIB)
	rm -f $@
	$(B4CC) -ar rcs $@ $(CLIB)
build/cmd/%: unix/cmd/%.c build/cmdlib.a $(LIBS)
	@mkdir -p build/cmd
	$(B4CC) -Wall -s -Iunix/cmd/lib -Iemu -o $@ $< build/cmdlib.a

build/fort/fc1: unix/fort/fc1.c $(LIBS)
	@mkdir -p build/fort
	$(B4CC) -Wall -s -o $@ $<
build/fort/libf.a: unix/fort/flib.c unix/fort/f77.h b4-tcc$(E)
	@mkdir -p build/fort
	$(B4CC) -Wall -c -o build/fort/flib.o $<
	rm -f $@
	$(B4CC) -ar rcs $@ build/fort/flib.o

build/tcc: $(TCCSRC) tcc/tccdefs_.h b4-tcc$(E) $(LIBS)
	$(B4CC) -s -Itcc -Iemu -o $@ tcc/tcc.c

# b4.c for unix: `st[sp++] = st[--sp] + st[--sp]' is undefined in C, and
# tcc, on any machine, does not do what gcc does; so push takes two steps
build/b4.c: b4.c Makefile
	sed 's/^#define push(v) .*/#define push(v) do { T v_ = (v); st[sp++] = v_; } while (0)/' b4.c > $@
build/b4: build/b4.c $(LIBS)
	$(B4CC) -s -w -o $@ $<

build/mkfs$(E): unix/tools/mkfs.c emu/b4isa.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Iemu -o $@ $<
build/empty:
	@mkdir -p build
	: > $@
build/usr.pro: unix/mkusr.sh $(wildcard tcc/* include/* include/sys/* lib/*.[cs] unix/kernel/* unix/cmd/* unix/cmd/lib/* unix/fort/*)
	sh unix/mkusr.sh > $@

root.dsk: build/mkfs$(E) unix/root.pro build/unix $(CMDS) build/tcc build/b4 build/empty $(wildcard unix/etc/*)
	build/mkfs$(E) $@ 7200 768 -k build/unix unix/root.pro
usr.dsk: build/mkfs$(E) build/usr.pro build/unix build/fort/fc1 build/fort/libf.a build/b4.c $(LIBS)
	build/mkfs$(E) $@ 7200 768 build/usr.pro

run: all
	./b4emu$(E) root.dsk usr.dsk

fixpoint: all
	./b4emu$(E) -u build/tcc -Bx -s -Itcc -Iemu -Itcc/include -Iinclude -Llib -o build/tcc2 tcc/tcc.c
	cmp build/tcc build/tcc2
	./b4emu$(E) -u build/tcc2 -Bx -s -Itcc -Iemu -Itcc/include -Iinclude -Llib -o build/tcc3 tcc/tcc.c
	cmp build/tcc2 build/tcc3

test: all
	sh unix/test/run.sh

clean:
	rm -rf build b4emu$(E) b4-tcc$(E) lib/libc.a lib/crt0.o root.dsk usr.dsk tcc/tccdefs_.h
.PHONY: all run fixpoint test clean
