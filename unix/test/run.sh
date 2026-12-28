# run.sh [-u] [name...]: type each name.in at a fresh unix, compare what
# comes out with name.out; -u makes that the new name.out.
# EMUFLAGS=-c runs the operators defined in b4 as they are, call by call.
# In a .in file a line ^D is the end of a file, ^C an interrupt, ^Q a quit.
u=; [ "$1" = -u ] && u=1 && shift
[ $# = 0 ] && set -- $(cd unix/test && ls *.in | sed 's/\.in$//')
emu=./b4emu; mkfs=build/mkfs; [ -f b4emu.exe ] && emu=./b4emu.exe && mkfs=build/mkfs.exe
d=build/test; mkdir -p $d; bad=0
for t; do
    # new disks: root.dsk and usr.dsk may have been in use
    $mkfs $d/root.dsk 7200 768 -k build/unix unix/root.pro >/dev/null
    $mkfs $d/usr.dsk 7200 768 build/usr.pro >/dev/null; rm -f $d/tape
    { echo root; cat unix/test/$t.in; } | tr -d '\r' |
        sed "s/^^D\$/$(printf '\004')/; s/^^C\$/$(printf '\177')/; s/^^Q\$/$(printf '\034')/" > $d/in
    timeout ${TIMEOUT:-300} $emu $EMUFLAGS -t 0 $d/tape $d/root.dsk $d/usr.dsk < $d/in > $d/raw 2>&1
    echo "exit $?" >> $d/raw
    # times and sizes are not compared
    tr -d '\r' < $d/raw | sed 's/[A-Z][a-z][a-z]  *[0-9]* [0-9][0-9]:[0-9][0-9]\(:[0-9][0-9]\)*/DATE/g; /^\(tim\|ovh\|dsk\|idl\|usr\) .*[0-9]\.[0-9]$/s/ .*//
            s/^ *[0-9][0-9]* \(used\|free\|last\|large\|indirect\)$/N \1/; s/^[0-9]*+[0-9]*$/N+N/
            s/^\( *[0-7]* *[0-9]*\) *[0-9]* *[0-9]* DATE/\1 N N DATE/' > $d/$t.out
    if [ "$u" ]; then cp $d/$t.out unix/test/$t.out; echo "$t: written"
    elif cmp -s $d/$t.out unix/test/$t.out; then echo "$t: ok"
    else echo "$t: DIFFERENT"; diff unix/test/$t.out $d/$t.out | head -20; bad=1; fi
done
exit $bad
