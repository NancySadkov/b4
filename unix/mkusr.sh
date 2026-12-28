# writes the list of the /usr disk
echo "# the disk, rk0: /usr"
for d in "bin 3" "fort 3" "include 3" "include/sys 3" "lib 3" "sys 1" "jfo 4" "ken 6" "dmr 7" "jack 10" "src 3" "src/tcc 3" "src/cmd 3" "src/lib 3" "src/kernel 3" "src/fort 3" "games 3"; do set -- $d; echo "d /$1 016 $2"; done
seen=" "
f() {   # names are cut to 8 characters: two must not become one
    n=${2##*/}; k=$1/$(echo $n | cut -c1-8)
    case $seen in *" $k "*) echo "mkusr: $2: the name is taken" >&2;; esac
    seen="$seen$k "; echo "t $1/$n 016 3 $2"
}
for x in tcc/include/*.h include/*.h; do case $x in tcc/include/tccdefs.h) ;; *) f /include $x;; esac; done
for x in include/sys/*.h; do f /include/sys $x; done
echo "f /lib/crt0.o 016 3 lib/crt0.o"; echo "f /lib/libc.a 016 3 lib/libc.a"; echo "f /lib/libf.a 016 3 build/fort/libf.a"
echo "f /fort/fc1 036 3 build/fort/fc1"; echo "t /include/f77.h 016 3 unix/fort/f77.h"
echo "f /sys/unix 036 1 build/unix"
for x in $(ls tcc/*.[ch] tcc/stab.def) emu/b4isa.h; do f /src/tcc $x; done
for x in unix/kernel/*; do f /src/kernel $x; done
for x in unix/cmd/*.c; do f /src/cmd $x; done
echo "d /src/cmd/lib 016 3"; for x in unix/cmd/lib/*; do f /src/cmd/lib $x; done
for x in lib/*.[cs]; do f /src/lib $x; done
for x in unix/fort/*.[ch]; do f /src/fort $x; done
echo "d /src/test 016 3"; for x in unix/test/*.c; do f /src/test $x; done
echo "t /src/b4.c 016 3 build/b4.c"
