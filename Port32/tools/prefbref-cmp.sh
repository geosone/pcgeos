#!/bin/sh
# prefbref-cmp.sh -- the preference modules Computer and Background in
# the original 16-bit GEOS and in the C port, side by side (as
# teref-cmp.sh the Text File Editor): each module's dialog as it comes
# up in Preferences.
#
#   prefbref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/prefbref with only the module compared in
# SYSTEM\PREF, "[prefmgr] features" all of them, the manager
# (world/prefmgr.geo) started by geosrun.sh in QEMU (TCG) at 640x480,
# the module opened from the keyboard (PREFBREF_KEYS: QEMU monitor
# sendkey commands, default Return at 40 s: the first icon has the
# focus) and the screen dumped after PREFBREF_WAIT seconds (default
# 60).  The port: library.pref.prefcomp and .prefbg with their dialog
# up (step 2, PREFMOD_SHOT), the module brought up as PrefMgr does by
# Geode/pfmbtest.goc.  Results: Local/shots/prefbref-{comp,bg}.png
# (original), prefbport-*.png and prefbcmp-*.png (original left, port
# right), and the number of differing pixels of each screen.
#
# (2026-12-12: PrefMgr of the original stops in QEMU with DOS' "too many
# open files" and "cannot load strings file" as it builds its table of
# contents, before a module is up: then only the port's screens are
# made.)
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/prefbref
wait=${PREFBREF_WAIT:-60}
mkdir -p "$shots"
rm -f "$shots"/prefbref-*.png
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
    GEOSRUN_MONITOR=${PREFBREF_KEYS:-40:sendkey ret} \
	"$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
	"$work/t/world/prefmgr.geo" >"$work/geosrun-$1.log" 2>&1 || true
    if [ -f "$work/run/screen.png" ]; then
	cp "$work/run/screen.png" "$shots/prefbref-$1.png"
    else
	echo "$1: the original made no screen ($work/geosrun-$1.log)" >&2
    fi
}
ref comp prefcomp.geo
ref bg prefbg.geo

for n in comp bg; do
    (cd "$build" && PREFMOD_SHOT=$work/port-$n%d.ppm GEOS_AUDIO=null \
	ctest -R "^library.pref.pref$n\$" >/dev/null) || true
    magick "$work/port-${n}2.ppm" "$shots/prefbport-$n.png"
    [ -f "$shots/prefbref-$n.png" ] || continue
    magick "$shots/prefbref-$n.png" "$shots/prefbport-$n.png" +append \
	"$shots/prefbcmp-$n.png"
    echo "$n: $(magick compare -metric AE -fuzz 6% \
	"$shots/prefbref-$n.png" "$shots/prefbport-$n.png" null: 2>&1) \
pixels differ ($shots/prefbcmp-$n.png)"
done
