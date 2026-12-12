#!/bin/sh
# dmpref-cmp.sh -- the Screen Dumper at its start (the primary, its
# options) in the original 16-bit GEOS and in the C port, side by
# side (as calref-cmp.sh Calendar).
#
#   dmpref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/dmpref with an empty DOCUMENT folder, the
# dumper (world/desk_acc.000/dump.geo) started by geosrun.sh in QEMU
# (TCG) at 640x480 and the screen dumped after DMPREF_WAIT seconds (default 60).
# The port: app.dump's step 1 (DUMP_SHOT).  Results:
# Local/shots/dmpref-start.png (original), dmpport-start.png and
# dmpcmp-start.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/dmpref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${DMPREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/dump.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/dmpref-start.png"

(cd "$build" && DUMP_SHOT=$work/port%d.ppm DUMP_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.dump$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/dmpport-start.png"
magick "$shots/dmpref-start.png" "$shots/dmpport-start.png" +append \
    "$shots/dmpcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/dmpref-start.png" "$shots/dmpport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/dmpcmp-start.png"
