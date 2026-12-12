#!/bin/sh
# pfref-cmp.sh -- the Performance Meter running (the primary with its
# meters) in the original 16-bit GEOS and in the C port, side by
# side (as teref-cmp.sh the Text File Editor).
#
#   pfref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/pfref with an empty DOCUMENT folder, the
# meter (world/desk_acc.000/perf.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after PFREF_WAIT seconds (default 60).
# The port: app.perf's step 2 (PERF_SHOT).  Results:
# Local/shots/pfref-run.png (original), pfport-run.png and
# pfcmp-run.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/pfref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${PFREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/perf.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/pfref-run.png"

(cd "$build" && PERF_SHOT=$work/port%d.ppm PERF_SHOT_AT=2 \
    GEOS_AUDIO=null ctest -R '^app.perf$' >/dev/null) || true
magick "$work/port2.ppm" "$shots/pfport-run.png"
magick "$shots/pfref-run.png" "$shots/pfport-run.png" +append \
    "$shots/pfcmp-run.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/pfref-run.png" "$shots/pfport-run.png" null: 2>&1) \
pixels differ"
echo "$shots/pfcmp-run.png"
