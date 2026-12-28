# split.awk -- one C file to a file for each function.  What is outside of
# functions goes to all of them.  A function starts at the left margin with a
# line that has a "(" and no ";" at its end, and ends with a "}" there or, when
# it is all on one line, with that line.
{ sub(/\r$/, "") }
!in_f && /^[a-zA-Z_].*\(/ && !/;[ \t]*$/ && !/^typedef/ && !/^extern/ {
    s = $0; sub(/\(.*/, "", s); sub(/.*[ *]/, "", s)
    name[++n] = s; in_f = 1
}
in_f { body[n] = body[n] $0 "\n"; if (/^\}/ || /^[a-zA-Z_].*\}[ \t]*$/) in_f = 0; next }
{ head[++nh] = $0 }
END {
    for (i = 1; i <= n; i++) {
        f = dir "/" name[i] ".c"
        for (j = 1; j <= nh; j++) print head[j] > f
        printf "%s", body[i] > f
        close(f)
    }
}
