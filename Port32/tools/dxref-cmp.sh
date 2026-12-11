#!/bin/sh
# dxref-cmp.sh -- GeoDex ("Contacts") at its start (the primary with its
# new default document, an empty card, the letter tabs) in the original
# 16-bit GEOS and in the C port, side by side (as sbref-cmp.sh the
# Scrapbook).
#
#   dxref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/dxref with an empty DOCUMENT folder, GeoDex
# (world/geodex.geo) started by geosrun.sh in QEMU (TCG) at 640x480 and
# the screen dumped after DXREF_WAIT seconds (default 60).  The port:
# app.geodex's step 1 (GEODEX_SHOT).  Results: Local/shots/dxref-start.png
# (original), dxport-start.png and dxcmp-start.png (original left, port
# right), and the number of differing pixels of the whole screen.  The
# original runs in 64K colours (hence the fuzz) on its wallpaper; its
# application has no focus at the time of the dump and the pointer is
# over the window, so the title, the text cursor of the name field and
# the pointer differ (in the window 1900 pixels, nothing else).  The
# task bar shows "Contacts" there: the reference build predates the task
# bar's document titles.
#
# DXREF_DOC=<file>: that document (one the port wrote) is the original's
# default document, so its records show in the original.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/dxref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
# DXREF_DOC: a document opened as the default one (MY_CONTA.000)
[ -z "${DXREF_DOC:-}" ] || cp "$DXREF_DOC" "$work/t/document/MY_CONTA.000"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${DXREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/geodex.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/dxref-start.png"

(cd "$build" && GEODEX_SHOT=$work/port%d.ppm GEODEX_SHOT_AT=1 \
    GEOS_AUDIO=null ctest -R '^app.geodex$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/dxport-start.png"
magick "$shots/dxref-start.png" "$shots/dxport-start.png" +append \
    "$shots/dxcmp-start.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/dxref-start.png" "$shots/dxport-start.png" null: 2>&1) \
pixels differ"
echo "$shots/dxcmp-start.png"
