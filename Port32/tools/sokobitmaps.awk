# sokobitmaps.awk -- the bitmaps of Sokoban's sokobanBitmaps.asm as C data:
#
#   awk -f sokobitmaps.awk sokobanBitmaps.asm > bitmaps.goc.in
#
# Reads "<name> chunk Bitmap", "Bitmap <w,h,compact,type>" and the "db"
# lines after it.  Writes each bitmap as a struct of Bitmap and its bytes
# (as Port32/tools/asmbitmaps.awk does for "label byte" ones).
BEGIN { n = 0 }
{ sub(/\r$/, ""); sub(/;.*/, "") }
/^[A-Za-z_0-9]+[ \t]+chunk[ \t]+Bitmap/ {
    name = $1; names[n] = name; nbytes[n] = 0; cur = n; n++; next
}
/Bitmap[ \t]*</ && cur >= 0 {
    s = $0; sub(/.*Bitmap[ \t]*</, "", s); sub(/>.*/, "", s)
    gsub(/mask[ \t]+BM_MASK/, "BMT_MASK", s)
    gsub(/[ \t]+or[ \t]+/, "|", s)
    gsub(/[ \t]/, "", s); hdr[cur] = s; next
}
/^[ \t]*db[ \t]/ {
    s = $0; sub(/^[ \t]*db[ \t]+/, "", s); k = split(s, a, /[ \t]*,[ \t]*/)
    for (i = 1; i <= k; i++) {
	v = a[i]; gsub(/[ \t]/, "", v)
	if (v == "") continue
	if (v ~ /h$/) { sub(/h$/, "", v); v = "0x" v }
	data[cur, nbytes[cur]++] = v
    }
    next
}
END {
    for (i = 0; i < n; i++) {
	printf "static const struct {\n    Bitmap\th;\n    byte\td[%d];\n} %s = {\n", nbytes[i], names[i]
	printf "    { %s },\n    {", hdr[i]
	for (j = 0; j < nbytes[i]; j++)
	    printf "%s%s", (j % 8 == 0 ? "\n\t" : " "), data[i, j] (j + 1 < nbytes[i] ? "," : "")
	printf "\n    }\n};\n\n"
    }
}
