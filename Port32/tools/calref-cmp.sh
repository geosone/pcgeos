#!/bin/sh
# calref-cmp.sh -- Calendar at its start (the primary with its new
# default document, the month and the day's events) in the original
# 16-bit GEOS and in the C port, side by side (as dxref-cmp.sh GeoDex).
#
#   calref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/calref with an empty DOCUMENT folder,
# Calendar (world/geoplan.geo) started by geosrun.sh in QEMU (TCG) at
# 640x480 and the screen dumped after CALREF_WAIT seconds (default 60).
# The port: app.calendar's step 1 (CALENDAR_SHOT).  Results:
# Local/shots/calref-start.png (original), calport-start.png and
# calcmp-start.png (original left, port right), and the number of
# differing pixels of the whole screen.  Both show today: the dates
# differ only when the two runs straddle midnight.
#
# CALREF_DOC=<file>: that document (one the port wrote) is the
# original's default document, so its events show in the original.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/calref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
# CALREF_DOC: a document opened as the default one (MY_SCHED.000)
[ -z "${CALREF_DOC:-}" ] || cp "$CALREF_DOC" "$work/t/document/MY_SCHED.000"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${CALREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/geoplan.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/calref-start.png"

(cd "$build" && CALENDAR_SHOT=$work/port%d.ppm CALENDAR_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.calendar$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/calport-start.png"
magick "$shots/calref-start.png" "$shots/calport-start.png" +append \
    "$shots/calcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/calref-start.png" "$shots/calport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/calcmp-start.png"
