#!/bin/sh
# prefloref-cmp.sh -- the Lights Out module's dialog (preflo.geo) in the
# original 16-bit GEOS and in the C port, side by side (as
# pntcref-cmp.sh the KidGuard module).
#
#   prefloref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/prefloref with only preflo.geo in
# SYSTEM\PREF, "[prefmgr] features" all of them, the manager
# (world/prefmgr.geo) started by geosrun.sh in QEMU (TCG) at 640x480,
# the module opened by a click on its icon at about (165,155) (or
# PREFLOREF_MONITOR: QEMU monitor commands) and the screen dumped after
# PREFLOREF_WAIT seconds (default 100).  PrefMgr opens more files than
# the FILES=40 of the DOS base image allows ("too many open files" as it
# builds its table of contents): the run uses a copy of the image with
# FILES=200 in its CONFIG.SYS.  The port: library.pref.preflo's step 2
# (PREFMOD_SHOT), the dialog as Geode/pfmbtest.goc brings it up the
# way PrefMgr does.  Results: Local/shots/prefloref-dialog.png
# (original), prefloport-dialog.png and preflocmp-dialog.png (original
# left, port right), and the number of differing pixels.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), mtools, ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
base=${DOSRUN_BASE_IMG:-$main/Local/dosbase.img}
shots=$top/Local/shots
work=$HOME/mars/.tmptest/prefloref
mkdir -p "$shots"
rm -rf "${work:?}"
mkdir -p "$work"

# the DOS image with more files
cp "$base" "$work/base.img"
mtype -i "$work/base.img@@32256" ::CONFIG.SYS |
    sed 's/^FILES=.*/FILES=200/' >"$work/CONFIG.SYS"
mcopy -o -i "$work/base.img@@32256" "$work/CONFIG.SYS" ::CONFIG.SYS
DOSRUN_BASE_IMG=$work/base.img
export DOSRUN_BASE_IMG

cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
for f in "$work/t/system/pref/"*.geo; do
    [ "$(basename "$f")" = preflo.geo ] || rm -f "$f"
done
rm -f "$work/t/privdata/"*.toc "$work/t/privdata/"*.TOC 2>/dev/null || true
m="60:mouse_move -2000 -2000;61:mouse_move -2000 -2000"
n=0; t=63
step() {
    m="$m;$t:mouse_move $1 $2"
    n=$((n + 1))
    [ $((n % 3)) = 0 ] && t=$((t + 1))
    return 0
}
i=0; while [ $i -lt 41 ]; do step 4 4; i=$((i + 1)); done
i=0; while [ $i -lt 2 ]; do step 4 0; i=$((i + 1)); done
m="$m;$((t + 2)):mouse_button 1;$((t + 3)):mouse_button 0"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${PREFLOREF_WAIT:-100} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
GEOSRUN_INI="prefmgr:features=65280" \
GEOSRUN_MONITOR=${PREFLOREF_MONITOR:-$m} \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/prefmgr.geo" >"$work/geosrun.log" 2>&1 || true
rm -f "$work/base.img"
cp "$work/run/screen.png" "$shots/prefloref-dialog.png"
(cd "$build" && PREFMOD_SHOT=$work/port%d.ppm \
    GEOS_AUDIO=null ctest -R '^library.pref.preflo$' >/dev/null) || true
magick "$work/port2.ppm" "$shots/prefloport-dialog.png"
magick "$shots/prefloref-dialog.png" "$shots/prefloport-dialog.png" +append \
    "$shots/preflocmp-dialog.png"
echo "dialog: $(magick compare -metric AE -fuzz 6% \
    "$shots/prefloref-dialog.png" "$shots/prefloport-dialog.png" null: 2>&1) \
pixels differ"
echo "$shots/preflocmp-dialog.png"
