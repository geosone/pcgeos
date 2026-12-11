#!/bin/sh
# gwref-cmp.sh -- GeoWrite at its start (the primary with the New/Open
# dialog) in the original 16-bit GEOS and in the C port, side by side.
#
#   gwref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/gwref, GeoWrite started by geosrun.sh in QEMU
# at 640x480 and the screen dumped after 70 seconds.  QEMU runs without
# KVM (TCG): with KVM the 16-bit GEOS stops with a general protection
# fault as GeoWrite comes up (Loader32 prints it as "cannot load strings
# file (geos.str)", the text it has for any error without geos.str).
# The port: app.geowrite's step 1 (GEOWRITE_SHOT).  Results:
# Local/shots/gwref-start.png (original), gwport-start.png and
# gwcmp-start.png (original left, port right), and the number of
# differing pixels of the dialog and of the toolbars.  The original runs
# in 64K colours (hence the fuzz); its application has no focus at the
# time of the dump, so the titles and the dialog's focused button
# differ; the toolbars and the tool column do not differ at all.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/gwref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=70 GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/write.geo" >"$work/geosrun.log" 2>&1 || true
cp "$work/run/screen.png" "$shots/gwref-start.png"

(cd "$build" && GEOWRITE_SHOT=$work/port%d.ppm GEOWRITE_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.geowrite$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/gwport-start.png"
magick "$shots/gwref-start.png" "$shots/gwport-start.png" +append \
    "$shots/gwcmp-start.png"
cmp() {
    magick "$shots/gwref-start.png" -crop "$2" +repage "$work/a.png"
    magick "$shots/gwport-start.png" -crop "$2" +repage "$work/b.png"
    echo "$1: $(magick compare -metric AE -fuzz 6% "$work/a.png" \
	"$work/b.png" null: 2>&1) pixels differ"
}
cmp "dialog (below its title)" 318x250+160+125
cmp "toolbars" 640x48+0+20
cmp "tools" 26x240+4+62
echo "$shots/gwcmp-start.png"
