# asmbitmaps.awk -- the bitmaps of an asm file as C data (used once to
# make the .goc files of Appl/Games/Mine; the output is checked in).
#
#   awk -v PREFIX=Mono_ -f asmbitmaps.awk x.asm
#
# Reads "<label> label byte", "Bitmap <w,h,compact,type>" and the "db"
# lines after it, and the "dw offset <label>" table, "dw 0,..." gaps
# included.  Writes each bitmap as a struct of Bitmap and its bytes and
# the table as an array of pointers (NULL for 0).
BEGIN { n = 0; intable = 0; nt = 0 }
{ sub(/\r$/, ""); sub(/;.*/, "") }
/^[A-Za-z_0-9]+[ \t]+label[ \t]+byte/ {
    name = $1; names[n] = name; nbytes[n] = 0; cur = n; n++; intable = 0; next
}
/^[A-Za-z_0-9]+[ \t]+label[ \t]+word/ { intable = 1; next }
/Bitmap[ \t]*</ {
    s = $0; sub(/.*Bitmap[ \t]*</, "", s); sub(/>.*/, "", s)
    gsub(/[ \t]/, "", s); hdr[cur] = s; next
}
/^[ \t]*db[ \t]/ && !intable {
    s = $0; sub(/^[ \t]*db[ \t]+/, "", s); k = split(s, a, /[ \t]*,[ \t]*/)
    for (i = 1; i <= k; i++) {
	v = a[i]; gsub(/[ \t]/, "", v)
	if (v == "") continue
	if (v ~ /h$/) { sub(/h$/, "", v); v = "0x" v }
	data[cur, nbytes[cur]++] = v
    }
    next
}
/^[ \t]*dw[ \t]/ && intable {
    s = $0; sub(/^[ \t]*dw[ \t]+/, "", s); k = split(s, a, /[ \t]*,[ \t]*/)
    for (i = 1; i <= k; i++) {
	v = a[i]; sub(/^[ \t]+/, "", v); sub(/[ \t]+$/, "", v)
	if (v == "") continue
	if (v ~ /^offset[ \t]/) { sub(/^offset[ \t]+/, "", v); tab[nt++] = v }
	else tab[nt++] = "0"
    }
}
END {
    for (i = 0; i < n; i++) {
	printf "static const struct {\n    Bitmap\th;\n    byte\td[%d];\n} %s = {\n", nbytes[i], names[i]
	printf "    { %s },\n    {", hdr[i]
	for (j = 0; j < nbytes[i]; j++)
	    printf "%s%s", (j % 8 == 0 ? "\n\t" : " "), data[i, j] (j + 1 < nbytes[i] ? "," : "")
	printf "\n    }\n};\n\n"
    }
    printf "const Bitmap *const %s[%d] = {", TABLE, nt
    for (j = 0; j < nt; j++) {
	e = (tab[j] == "0") ? "NULL" : "(const Bitmap *) &" tab[j]
	printf "%s%s%s", (j % 2 == 0 ? "\n    " : " "), e, (j + 1 < nt ? "," : "")
    }
    printf "\n};\n"
}
