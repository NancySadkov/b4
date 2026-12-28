# the drum, rf0: /
d /dev 016 0
s /dev/tty 1
s /dev/tty8 1
s /dev/ppt 2
s /dev/mem 3
s /dev/rf0 4
s /dev/rk0 5
s /dev/tap0 6
s /dev/tap1 7
s /dev/tap2 8
s /dev/tap3 9
s /dev/tap4 10
s /dev/tap5 11
s /dev/tap6 12
s /dev/tap7 13
s /dev/tty0 14
s /dev/tty1 15
s /dev/tty2 16
s /dev/tty3 17
s /dev/tty4 18
s /dev/tty5 19
s /dev/tty6 20
s /dev/tty7 21
s /dev/lpr 22
d /bin 016 3
d /etc 016 0
d /usr 016 0
d /tmp 017 0
f /bin/: 036 3 build/cmd/colon
f /bin/ar 036 3 build/cmd/ar
f /bin/as 036 3 build/cmd/as
f /bin/b4 036 3 build/b4
f /bin/bas 036 3 build/cmd/bas
f /bin/cal 036 3 build/cmd/cal
f /bin/cat 036 3 build/cmd/cat
f /bin/cc 036 3 build/cmd/cc
f /bin/chball 036 3 build/cmd/chball
f /bin/check 036 3 build/cmd/check
f /bin/chmod 036 3 build/cmd/chmod
f /bin/chown 036 3 build/cmd/chown
f /bin/cmp 036 3 build/cmd/cmp
f /bin/cp 036 3 build/cmd/cp
f /bin/date 036 3 build/cmd/date
f /bin/db 036 3 build/cmd/db
f /bin/dc 036 3 build/cmd/dc
f /bin/df 036 3 build/cmd/df
f /bin/ds 036 3 build/cmd/ds
f /bin/dsw 036 3 build/cmd/dsw
f /bin/du 036 3 build/cmd/du
f /bin/echo 036 3 build/cmd/echo
f /bin/ed 036 3 build/cmd/ed
f /bin/exit 036 3 build/cmd/exit
f /bin/fc 036 3 build/cmd/fc
f /bin/fed 036 3 build/cmd/fed
f /bin/find 036 3 build/cmd/find
f /bin/form 036 3 build/cmd/form
f /bin/goto 036 3 build/cmd/goto
f /bin/if 036 3 build/cmd/if
f /bin/ld 036 3 build/cmd/ld
f /bin/ln 036 3 build/cmd/ln
f /bin/login 076 0 build/cmd/login
f /bin/ls 036 3 build/cmd/ls
f /bin/mail 076 0 build/cmd/mail
f /bin/maki 036 3 build/cmd/maki
f /bin/mesg 076 0 build/cmd/mesg
f /bin/mkdir 076 0 build/cmd/mkdir
f /bin/mv 036 3 build/cmd/mv
f /bin/nm 036 3 build/cmd/nm
f /bin/od 036 3 build/cmd/od
f /bin/pr 036 3 build/cmd/pr
f /bin/rew 036 3 build/cmd/rew
f /bin/rm 036 3 build/cmd/rm
f /bin/rmdir 076 0 build/cmd/rmdir
f /bin/roff 036 3 build/cmd/roff
f /bin/sh 036 3 build/cmd/sh
f /bin/size 036 3 build/cmd/size
f /bin/skip 036 3 build/cmd/skip
f /bin/sort 036 3 build/cmd/sort
f /bin/stat 036 3 build/cmd/stat
f /bin/strip 036 3 build/cmd/strip
f /bin/stty 036 3 build/cmd/stty
f /bin/su 076 0 build/cmd/su
f /bin/sum 036 3 build/cmd/sum
f /bin/tap 036 3 build/cmd/tap
f /bin/tcc 036 3 build/tcc
f /bin/tm 036 3 build/cmd/tm
f /bin/tty 036 3 build/cmd/tty
l /bin/un /bin/nm
f /bin/wc 036 3 build/cmd/wc
f /bin/who 036 3 build/cmd/who
f /bin/write 036 3 build/cmd/write
f /etc/as2 036 3 build/cmd/as2
f /etc/getty 036 0 build/cmd/getty
f /etc/glob 036 0 build/cmd/glob
f /etc/init 036 0 build/cmd/init
l /etc/msh /bin/sh
l /etc/std0 /bin/tap
t /etc/motd 016 0 unix/etc/motd
t /etc/passwd 016 0 unix/etc/passwd
t /etc/uids 016 0 unix/etc/uids
t /etc/suftab 016 0 unix/etc/suftab
f /tmp/wtmp 016 0 build/empty
