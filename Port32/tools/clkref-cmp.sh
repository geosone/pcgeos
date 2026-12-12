#!/bin/sh
# clkref-cmp.sh -- the Clock at its start (the options primary and the
# digital clock) in the original 16-bit GEOS and in the C port, side by
# side (as teref-cmp.sh the Text File Editor).
#
#   clkref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/clkref with an empty DOCUMENT folder, the
# Clock (world/desk_acc.000/clock.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after CLKREF_WAIT seconds (default 60);
# the time shown differs between the two by the minutes between the runs.
# The port: app.clock's step 1 (CLOCK_SHOT).  Results:
# Local/shots/clkref-start.png (original), clkport-start.png and
# clkcmp-start.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/clkref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${CLKREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/clock.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/clkref-start.png"

(cd "$build" && CLOCK_SHOT=$work/port%d.ppm CLOCK_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.clock$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/clkport-start.png"
magick "$shots/clkref-start.png" "$shots/clkport-start.png" +append \
    "$shots/clkcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/clkref-start.png" "$shots/clkport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/clkcmp-start.png"
