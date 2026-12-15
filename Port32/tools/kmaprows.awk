# kmaprows.awk -- the rows of one keyboard layout's expectation table for
# Port32/Tests/Driver/kbd_layouts.h, read from the asm driver's map
# (Driver/Keyboard/.../kmap*.def, the labelled KeyDef format) by a reader
# of its own, not by Tools/kmapgen, so the test checks kmapgen's tables.
#
#	gawk -f Port32/tools/kmaprows.awk Driver/Keyboard/German/Extended/kmapGermanExt.def
#
# One row { scan code, unshifted, shifted } for each of the keys the test
# presses (WANT), as C constants of char.h; a key whose characters are not
# plain (dead keys, special keys, values the test cannot name) is left out.
function norm(t) {
    gsub(/^[ \t]+|[ \t,]+$/, "", t)
    if (t ~ /^<C_BSW .*>$/) t = substr(t, 8, length(t) - 8)
    gsub(/^[ \t]+|[ \t]+$/, "", t)
    return t
}
function ok(t) { return (t ~ /^C_[A-Z0-9_]+$/ || t ~ /^'[^'\\]'$/) }
function emit(sc, fl, un, sh) {
    un = norm(un); sh = norm(sh)
    if (fl ~ /KD_ACCENT($|[^A-Z])/ || fl ~ /KEY_SOLO|KEY_SHIFT|KEY_TOGGLE|KEY_NUMPAD/) return
    if (seen[sc]++ || !(sc in want) || !ok(un) || !ok(sh)) return
    printf "    { 0x%02x, %s, %s },\n", sc, un, sh
}
BEGIN {
    n = split("2 10 15 1a 1b 27 28 29 2b 2c 33 34 35 56", w, " ")
    for (i = 1; i <= n; i++) want[strtonum("0x" w[i])] = 1
}
{ sub(/\r$/, "") }
/SCAN CODE[ \t]+(0x[0-9a-fA-F]+|[0-9a-fA-F]+)/ {
    match($0, /SCAN CODE[ \t]+(0x[0-9a-fA-F]+|[0-9a-fA-F]+)/)
    s = substr($0, RSTART, RLENGTH); sub(/SCAN CODE[ \t]+/, "", s)
    sc = (s ~ /^0x/) ? strtonum(s) : strtonum("0x" s); k = 0; next
}
sc != "" {
    line = $0; sub(/;.*/, "", line); gsub(/^[ \t]+|[ \t,]+$/, "", line)
    if (line == "") next
    g[++k] = line
    if (k == 3) { emit(sc, g[1], g[2], g[3]); sc = "" }
}
