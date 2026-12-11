#!/bin/sh
# teref-cmp.sh -- the Text File Editor at its start (the primary, no
# document open) in the original 16-bit GEOS and in the C port, side by
# side (as calref-cmp.sh Calendar).
#
#   teref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/teref with an empty DOCUMENT folder, the
# editor (world/desk_acc.000/tedit.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after TEREF_WAIT seconds (default 60).
# The port: app.tedit's step 1 (TEDIT_SHOT).  Results:
# Local/shots/teref-start.png (original), teport-start.png and
# tecmp-start.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/teref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${TEREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/tedit.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/teref-start.png"

(cd "$build" && TEDIT_SHOT=$work/port%d.ppm TEDIT_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.tedit$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/teport-start.png"
magick "$shots/teref-start.png" "$shots/teport-start.png" +append \
    "$shots/tecmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/teref-start.png" "$shots/teport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/tecmp-start.png"
