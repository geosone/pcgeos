#!/bin/sh
# sbref-cmp.sh -- the Scrapbook at its start (the primary with its new
# default document, "Page 1 of 1 (Empty)") in the original 16-bit GEOS
# and in the C port, side by side.
#
#   sbref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/sbref with an empty DOCUMENT folder, the
# Scrapbook (world/desk_acc.000/scrapbk.geo) started by geosrun.sh in
# QEMU (TCG, as gwref-cmp.sh) at 640x480 and the screen dumped after
# SBREF_WAIT seconds (default 60).  The port: app.scrapbook's step 1
# (SCRAPBOOK_SHOT).  Results: Local/shots/sbref-start.png (original),
# sbport-start.png and sbcmp-start.png (original left, port right), and
# the number of differing pixels of the whole screen.  The original runs
# in 64K colours (hence the fuzz); its application has no focus at the
# time of the dump, so the title, the default trigger's focus ring and
# the mnemonic of "Name:" differ.  The task bar shows "Scrapbook" there:
# the reference build (2026-11-11) predates the task bar's document
# titles (3380d20e0), which the port has.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/sbref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${SBREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/desk_acc.000/scrapbk.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/sbref-start.png"

(cd "$build" && SCRAPBOOK_SHOT=$work/port%d.ppm SCRAPBOOK_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.scrapbook$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/sbport-start.png"
magick "$shots/sbref-start.png" "$shots/sbport-start.png" +append \
    "$shots/sbcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/sbref-start.png" "$shots/sbport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/sbcmp-start.png"
