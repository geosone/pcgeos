#!/bin/sh
# suref-cmp.sh -- the first screens of the Graphical Setup (setup.app)
# in the original 16-bit GEOS and in the C port, side by side (as
# teref-cmp.sh the Text File Editor).
#
#   suref-cmp.sh [BUILD]   (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/suref, "[system] continueSetup = true" in its
# geos.ini (so the UI starts setup), run by geosrun.sh in QEMU (TCG) at
# 640x480; for screen N (1 the introduction, 2 the video test, 3 the
# color test, 4 the mouse list) N-1 ENTER keys are sent (QEMU monitor
# "sendkey ret", SUREF_STEP seconds apart, the first after SUREF_WAIT
# seconds, default 70) and the screen dumped SUREF_STEP seconds after
# the last.  The port: app.setup's steps 1 to 4 (SETUP_SHOT).  Results:
# Local/shots/suref-N.png (original), suport-N.png and sucmp-N.png
# (original left, port right), and the number of differing pixels of
# each screen.
#
# 2026-12-12: the original stops as its UI starts setup (Loader32 prints
# "cannot load strings file (geos.str)", its text for any fault, as
# gwref-cmp.sh notes); the same tree without continueSetup comes up.
# Then only the port's screens are written.#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
wait=${SUREF_WAIT:-70}
step=${SUREF_STEP:-12}
shots=$top/Local/shots
work=$HOME/mars/.tmptest/suref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"

for n in 1 2 3 4; do
    keys=""
    i=1
    while [ $i -lt $n ]; do
	keys="$keys${keys:+;}$((wait + step * (i - 1))):sendkey ret"
	i=$((i + 1))
    done
    rm -rf "$work/run"
    DOSRUN_QEMU_ACCEL=tcg \
    GEOSRUN_TIMEOUT=$((wait + step * (n - 1))) \
    GEOSRUN_KEEP=$work/run \
    GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    GEOSRUN_INI="system:continueSetup=true" \
    GEOSRUN_MONITOR="$keys" \
	"$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
	>"$work/geosrun-$n.log" 2>&1 || true
    rm -f "$shots/suref-$n.png"
    [ -f "$work/run/screen.png" ] &&
	cp "$work/run/screen.png" "$shots/suref-$n.png"
done

(cd "$build" && SETUP_SHOT=$work/port%d.ppm SETUP_SHOT_AT=1,2,3,4 \
    GEOS_AUDIO=null ctest -R '^app.setup$' >/dev/null) || true
for n in 1 2 3 4; do
    magick "$work/port$n.ppm" "$shots/suport-$n.png"
    if [ ! -f "$shots/suref-$n.png" ]; then
	echo "screen $n: the original did not come up (geosrun-$n.log)"
	continue
    fi
    magick "$shots/suref-$n.png" "$shots/suport-$n.png" +append \
	"$shots/sucmp-$n.png"
    echo "screen $n: $(magick compare -metric AE -fuzz 6% \
	"$shots/suref-$n.png" "$shots/suport-$n.png" null: 2>&1) \
pixels differ ($shots/sucmp-$n.png)"
done
