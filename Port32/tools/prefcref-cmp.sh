#!/bin/sh
# prefcref-cmp.sh -- the preference modules International and Fonts in
# the original 16-bit GEOS and in the C port, side by side (as
# teref-cmp.sh the Text File Editor): each module's dialog as it comes
# up in Preferences.
#
#   prefcref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/prefcref with only the module compared in
# SYSTEM\PREF, "[prefmgr] features" all of them, the manager
# (world/prefmgr.geo) started by geosrun.sh in QEMU (TCG) at 640x480,
# the module opened from the keyboard (PREFCREF_KEYS: QEMU monitor
# sendkey commands, default Return at 40 s: the first icon has the
# focus) and the screen
# dumped after PREFCREF_WAIT seconds (default 60).  The port:
# library.pref.intl and .font after their first step (PMC_SHOT), the
# module brought up as PrefMgr does by Geode/pmctest.goc.  Results:
# Local/shots/prefcref-{intl,font}.png (original), prefcport-*.png and
# prefccmp-*.png (original left, port right), and the number of
# differing pixels of each screen.  (The 16-bit GEOS in QEMU does not
# get far drawing TrueType text: compare the frames and the gadgets.)
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/prefcref
wait=${PREFCREF_WAIT:-60}
mkdir -p "$shots"
rm -rf "${work:?}"
mkdir -p "$work"

ref() {	# NAME MODULE
    rm -rf "${work:?}/t" "${work:?}/run"
    cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
    for f in "$work/t/system/pref/"*.geo; do
	[ "$(basename "$f")" = "$2" ] || rm -f "$f"
    done
    rm -f "$work/t/privdata/"*.toc "$work/t/privdata/"*.TOC 2>/dev/null || true
    DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=$wait GEOSRUN_KEEP=$work/run \
    GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    GEOSRUN_INI="prefmgr:features=65280" \
    GEOSRUN_MONITOR=${PREFCREF_KEYS:-40:sendkey ret} \
	"$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
	"$work/t/world/prefmgr.geo" >"$work/geosrun-$1.log" 2>&1 || true
    cp "$work/run/screen.png" "$shots/prefcref-$1.png"
}
ref intl prefintl.geo
ref font preffont.geo

for s in intl:1 font:101; do
    n=${s%:*}
    (cd "$build" && PMC_SHOT=$work/port%d.ppm GEOS_AUDIO=null \
	ctest -R "^library.pref.$n\$" >/dev/null) || true
    magick "$work/port${s#*:}.ppm" "$shots/prefcport-$n.png"
    magick "$shots/prefcref-$n.png" "$shots/prefcport-$n.png" +append \
	"$shots/prefccmp-$n.png"
    echo "$n: $(magick compare -metric AE -fuzz 6% \
	"$shots/prefcref-$n.png" "$shots/prefcport-$n.png" null: 2>&1) \
pixels differ ($shots/prefccmp-$n.png)"
done
