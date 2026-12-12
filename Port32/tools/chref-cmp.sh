#!/bin/sh
# chref-cmp.sh -- the Character Map at its start (the primary, the map,
# nothing picked) in the original 16-bit GEOS and in the C port, side by
# side (as teref-cmp.sh the Text File Editor).
#
#   chref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/chref with an empty DOCUMENT folder, the
# map (world/desk_acc.000/charm.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after CHREF_WAIT seconds (default 60).
# The port: app.charm's step 1 (CHARM_SHOT).  Results:
# Local/shots/chref-start.png (original), chport-start.png and
# chcmp-start.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/chref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${CHREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/charm.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/chref-start.png"

(cd "$build" && CHARM_SHOT=$work/port%d.ppm CHARM_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.charm$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/chport-start.png"
magick "$shots/chref-start.png" "$shots/chport-start.png" +append \
    "$shots/chcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/chref-start.png" "$shots/chport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/chcmp-start.png"
