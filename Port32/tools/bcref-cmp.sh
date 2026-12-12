#!/bin/sh
# bcref-cmp.sh -- the Calculator at its start (the primary, the paper
# tape on) in the original 16-bit GEOS and in the C port, side by side
# (as teref-cmp.sh the Text File Editor).
#
#   bcref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/bcref, "[bigcalc] papertape = true", the
# Calculator (world/desk_acc.000/bigcalc.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after BCREF_WAIT seconds (default 60).
# The port: app.bigcalc's step 1 (BIGCALC_SHOT).  Results:
# Local/shots/bcref-start.png (original), bcport-start.png and
# bccmp-start.png (original left, port right), and the number of
# differing pixels of the whole screen.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/bcref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${BCREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run GEOSRUN_INI="bigcalc:papertape=true" \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/bigcalc.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/bcref-start.png"

(cd "$build" && BIGCALC_SHOT=$work/port%d.ppm BIGCALC_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.bigcalc$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/bcport-start.png"
magick "$shots/bcref-start.png" "$shots/bcport-start.png" +append \
    "$shots/bccmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/bcref-start.png" "$shots/bcport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/bccmp-start.png"
