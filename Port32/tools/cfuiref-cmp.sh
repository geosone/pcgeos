#!/bin/sh
# cfuiref-cmp.sh -- the Configure UI module's dialog (its first section,
# Appearance) in the original 16-bit GEOS and in the C port, side by
# side (as teref-cmp.sh the Text File Editor).
#
#   cfuiref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/cfuiref with only configui.geo in
# SYSTEM\PREF, "[prefmgr] features" all of them, the manager
# (world/prefmgr.geo) started by geosrun.sh in QEMU (TCG) at 640x480,
# the module opened by a click on its icon at about (165,155) (the
# pointer to the top left corner at 40 s, then in small steps without
# acceleration, about 0.95 pixels a step, as gmref-cmp.sh; or
# CFUIREF_MONITOR: QEMU monitor commands) and the screen dumped after
# CFUIREF_WAIT seconds (default 90).  (Tab, Tab, Return did not open
# it.)  The port:
# library.pref.configui's step 1 (CONFIGUI_SHOT), the dialog as
# Geode/cfuitest.goc brings it up the way PrefMgr does.  Results:
# Local/shots/cfuiref-dialog.png (original), cfuiport-dialog.png and
# cfuicmp-dialog.png (original left, port right), and the number of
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
work=$HOME/mars/.tmptest/cfuiref
mkdir -p "$shots"
rm -rf "${work:?}"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
for f in "$work/t/system/pref/"*.geo; do
    [ "$(basename "$f")" = configui.geo ] || rm -f "$f"
done
rm -f "$work/t/privdata/"*.toc "$work/t/privdata/"*.TOC 2>/dev/null || true
m="40:mouse_move -2000 -2000;41:mouse_move -2000 -2000"
n=0; t=43
step() {
    m="$m;$t:mouse_move $1 $2"
    n=$((n + 1))
    [ $((n % 3)) = 0 ] && t=$((t + 1))
    return 0
}
i=0; while [ $i -lt 41 ]; do step 4 4; i=$((i + 1)); done
i=0; while [ $i -lt 2 ]; do step 4 0; i=$((i + 1)); done
m="$m;$((t + 2)):mouse_button 1;$((t + 3)):mouse_button 0"
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${CFUIREF_WAIT:-90} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
GEOSRUN_INI="prefmgr:features=65280" \
GEOSRUN_MONITOR=${CFUIREF_MONITOR:-$m} \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/prefmgr.geo" >"$work/geosrun.log" 2>&1 || true
cp "$work/run/screen.png" "$shots/cfuiref-dialog.png"

(cd "$build" && CONFIGUI_SHOT=$work/port%d.ppm \
    GEOS_AUDIO=null ctest -R '^library.pref.configui$' >/dev/null) || true
magick "$work/port1.ppm" "$shots/cfuiport-dialog.png"
magick "$shots/cfuiref-dialog.png" "$shots/cfuiport-dialog.png" +append \
    "$shots/cfuicmp-dialog.png"
echo "dialog: $(magick compare -metric AE -fuzz 6% \
    "$shots/cfuiref-dialog.png" "$shots/cfuiport-dialog.png" null: 2>&1) \
pixels differ"
echo "$shots/cfuicmp-dialog.png"
