#!/bin/sh
# bnrref-cmp.sh -- GeoBanner at its start (the primary, no message yet:
# the empty preview) in the original 16-bit GEOS and in the C port, side
# by side (as teref-cmp.sh the Text File Editor).
#
#   bnrref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/bnrref, GeoBanner (world/extras/banner.geo)
# started by geosrun.sh in QEMU (TCG) at 640x480 and the screen dumped
# after BNRREF_WAIT seconds (default 60).  (Keys sent by the QEMU monitor
# did not reach the original's text, with or without a click into it,
# so the message is not typed there.)  The port: app.banner's step 1
# (BANNER_SHOT).  Results: Local/shots/bnrref-start.png (original),
# bnrport-start.png and bnrcmp-start.png (original left, port right),
# and the number of differing pixels of the whole screen.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/bnrref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${BNRREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/extras/banner.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/bnrref-start.png"

(cd "$build" && BANNER_SHOT=$work/port%d.ppm BANNER_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.banner$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/bnrport-start.png"
magick "$shots/bnrref-start.png" "$shots/bnrport-start.png" +append \
    "$shots/bnrcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/bnrref-start.png" "$shots/bnrport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/bnrcmp-start.png"
