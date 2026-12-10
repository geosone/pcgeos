#!/bin/sh
# gmref-cmp.sh -- GeoManager's DOCUMENT folder in the original 16-bit
# GEOS and in the C port, side by side.
#
#   gmref-cmp.sh [BUILD]          (default: build)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/gmref with a DOCUMENT folder of ALPHA.TXT,
# BETA.TXT and SUB (as app.geomanager makes it), GeoManager started by
# geosrun.sh in QEMU at 640x480; it opens WORLD, the mouse (QEMU monitor,
# GEOSRUN_MONITOR) clicks the Document button of the tool area at
# (250,383) and the screen is dumped.  The port: app.geomanager's step 3
# (GEOMANAGER_SHOT).  Result: Local/shots/gmref.png (original),
# gmport.png and gmcmp.png (original left, port right), and the number of
# differing pixels of the folder's content area.  The original runs in
# 64K colours, so the icons' colours differ by the RGB565 rounding.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick, socat.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
shots=$top/Local/shots
work=$HOME/mars/.tmptest/gmref
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
printf 'alpha\r\n' > "$work/t/document/alpha.txt"
printf 'beta, longer\r\n' > "$work/t/document/beta.txt"
mkdir "$work/t/document/sub"

# the pointer to the top left corner, then in small steps (no
# acceleration; about 0.95 pixels a step over this distance) to the
# Document button, three steps a second
m="45:mouse_move -2000 -2000;46:mouse_move -2000 -2000"
n=0; t=48
step() {
    m="$m;$t:mouse_move $1 $2"
    n=$((n + 1))
    [ $((n % 3)) = 0 ] && t=$((t + 1))
    return 0
}
i=0; while [ $i -lt 73 ]; do step 4 4; i=$((i + 1)); done
i=0; while [ $i -lt 38 ]; do step 0 4; i=$((i + 1)); done
i=0; while [ $i -lt 7 ]; do step -4 -4; i=$((i + 1)); done
i=0; while [ $i -lt 4 ]; do step 0 -4; i=$((i + 1)); done
m="$m;$((t + 2)):mouse_button 1;$((t + 3)):mouse_button 0"
GEOSRUN_MONITOR=$m GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
GEOSRUN_TIMEOUT=$((t + 14)) GEOSRUN_KEEP=$work/run \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/system/sysappl/manager.geo" >/dev/null 2>&1 || true
cp "$work/run/screen.png" "$shots/gmref.png"

(cd "$build" && GEOMANAGER_SHOT=$work/port%d.ppm GEOMANAGER_SHOT_AT=3 \
    GEOS_AUDIO=null ctest -R '^app.geomanager$' >/dev/null) || true
magick "$work/port3.ppm" "$shots/gmport.png"
magick "$shots/gmref.png" "$shots/gmport.png" +append "$shots/gmcmp.png"
magick "$shots/gmref.png" -crop 600x60+10+66 +repage "$work/a.png"
magick "$shots/gmport.png" -crop 600x60+10+66 +repage "$work/b.png"
echo "folder content: $(magick compare -metric AE -fuzz 3% "$work/a.png" "$work/b.png" null: 2>&1) pixels differ"
echo "$shots/gmcmp.png"
