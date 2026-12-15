# taipeiboard.awk -- the BoardInfo chunk of Appl/Games/Taipei/taipeiConfig.ui
# as C data (used once to make taipeiBoard.goh; the output is checked in).
#
#   awk -f taipeiboard.awk taipeiConfig.ui
#
# Reads the "BoardConfigBlock <type, index, left1, left2, right1, right2,
# top1..top4, level, <x, y>>" records (they span lines) and writes them
# as the initializers of BoardConfigBlock structures.
BEGIN { inrec = 0; n = 0 }
{ sub(/\r$/, "") }
/BoardConfigBlock[ \t]*</ && !/^[ \t]*\*/ {
    inrec = 1; rec = ""
    sub(/.*BoardConfigBlock[ \t]*</, "")
}
inrec {
    rec = rec " " $0
    if ($0 ~ />>/) {
	inrec = 0
	gsub(/[ \t]+/, " ", rec)
	sub(/^ /, "", rec)
	# "..., <x, y>>" : the position is a structure of its own
	sub(/<[ ]*/, "{ ", rec)
	sub(/>>.*/, " } }", rec)
	printf("    { %s%s\n", rec, (++n < 144) ? "," : "")
    }
}
END { if (n != 144) { print "taipeiboard.awk: " n " records, not 144" > "/dev/stderr"; exit 1 } }
