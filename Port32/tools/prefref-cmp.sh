#!/bin/sh
# prefref-cmp.sh -- the Preferences manager in the original 16-bit GEOS
# and in the C port, side by side (as teref-cmp.sh the Text File
# Editor): its main window, and the Keyboard module's dialog.
#
#   prefref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/prefref with only the modules the port has
# in its test (Keyboard, Geos, Sound, Date & Time, Task Switcher) in
# SYSTEM\PREF, "[prefmgr] features" all of them, the manager
# (world/prefmgr.geo) started by geosrun.sh in QEMU (TCG) at 640x480 and
# the screen dumped after PREFREF_WAIT seconds (default 60); a second
# run (dumped after PREFREF_KBD_WAIT, default 150: the module loads
# slowly under TCG) opens the Keyboard module with a click
# (PREFREF_KEYS: QEMU monitor commands; default a click at 40 s where
# the pointer starts, on the Keyboard trigger; the keyboard does not
# reach the manager there).
# The port: app.prefmgr's steps 1 and 3 (PREFMGR_SHOT).  Results:
# Local/shots/prefref-{main,kbd}.png (original), prefport-*.png and
# prefcmp-*.png (original left, port right), and the number of
# differing pixels of each screen.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/prefref
wait=${PREFREF_WAIT:-60}
mkdir -p "$shots"
rm -rf "${work:?}"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
for f in "$work/t/system/pref/"*.geo; do
    case $(basename "$f") in
    prefkbd.geo|prefos.geo|prefsnd.geo|preftd.geo|prefts.geo) ;;
    *) rm -f "$f" ;;
    esac
done
rm -f "$work/t/privdata/"*.toc "$work/t/privdata/"*.TOC 2>/dev/null || true

ref() {	# NAME WAIT [MONITOR]
    rm -rf "${work:?}/run"
    DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=$2 GEOSRUN_KEEP=$work/run \
    GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    GEOSRUN_INI="prefmgr:features=65280" GEOSRUN_MONITOR=${3:-} \
	"$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
	"$work/t/world/prefmgr.geo" >"$work/geosrun-$1.log" 2>&1 || true
    cp "$work/run/screen.png" "$shots/prefref-$1.png"
}
ref main "$wait"
ref kbd "${PREFREF_KBD_WAIT:-150}" "${PREFREF_KEYS:-40:mouse_button 1;41:mouse_button 0}"

(cd "$build" && PREFMGR_SHOT=$work/port%d.ppm PREFMGR_SHOT_AT=1,3 \
    GEOS_AUDIO=null ctest -R '^app.prefmgr$' >/dev/null) || true
for s in main:1 kbd:3; do
    n=${s%:*}
    magick "$work/port${s#*:}.ppm" "$shots/prefport-$n.png"
    magick "$shots/prefref-$n.png" "$shots/prefport-$n.png" +append \
	"$shots/prefcmp-$n.png"
    echo "$n: $(magick compare -metric AE -fuzz 6% \
	"$shots/prefref-$n.png" "$shots/prefport-$n.png" null: 2>&1) \
pixels differ ($shots/prefcmp-$n.png)"
done
