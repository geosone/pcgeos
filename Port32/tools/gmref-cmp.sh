#!/bin/sh
# gmref-cmp.sh -- GeoManager's DOCUMENT folder in the original 16-bit
# GEOS and in the C port, side by side.
#
#   gmref-cmp.sh [BUILD [WHAT]]   (default: build folder)
#
# WHAT: folder (the folder window), or one of GeoManager's boxes on a
# file selected by its first letter, opened by the File menu's shortcut:
# rename (ALPHA.TXT), duplicate (BETA.TXT), copy (BETA.TXT), move
# (ALPHA.TXT), delete (BETA.TXT: the question), info (BETA.TXT, Get
# Info), or a menu of the bar opened with BETA.TXT selected: file,
# view, options, disk, tree, utilities, window.  The port's copy, move
# and delete act on BETA~.TXT, GAMMA.TXT and BETA~.TXT (app.geomanager's
# rename and duplicate), so the names differ there.  Results: gmref-WHAT.png,
# gmport-WHAT.png, gmcmp-WHAT.png.
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble)
# copied to ~/mars/.tmptest/gmref with a DOCUMENT folder of ALPHA.TXT,
# BETA.TXT and SUB (as app.geomanager makes it), GeoManager started by
# geosrun.sh in QEMU at 640x480; it opens WORLD, the mouse (QEMU monitor,
# GEOSRUN_MONITOR) clicks the Document button of the tool area at
# (250,383) and the screen is dumped.  The port: app.geomanager's step 3
# (GEOMANAGER_SHOT).  Result: Local/shots/gmref-folder.png (original),
# gmport-folder.png and gmcmp-folder.png (original left, port right), and the number of
# differing pixels of the folder's content area.  The original runs in
# 64K colours, so the icons' colours differ by the RGB565 rounding.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick, socat.
set -eu
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${1:-$top/build}
what=${2:-folder}
case $what in
folder)    key=;  fkey=;             at=3 ;;
rename)    key=a; fkey=f2;           at=26 ;;
duplicate) key=b; fkey=f9;           at=31 ;;
copy)      key=b; fkey=f8;           at=35 ;;
move)      key=a; fkey=f7;           at=135 ;;
delete)    key=b; fkey=shift-delete; at=39 ;;
info)      key=b; fkey=ctrl-g;       at=41 ;;
file)      key=b; fkey=alt-f;        at=50 ;;
view)      key=b; fkey=alt-v;        at=51 ;;
options)   key=b; fkey=alt-o;        at=52 ;;
disk)      key=b; fkey=alt-d;        at=53 ;;
tree)      key=b; fkey=alt-t;        at=54 ;;
utilities) key=b; fkey=alt-u;        at=55 ;;
window)    key=b; fkey=alt-w;        at=56 ;;
*) echo "gmref-cmp: unknown WHAT $what" >&2; exit 2 ;;
esac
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
if [ -n "$key" ]; then
    # the file by its first letter once the folder is drawn (about 12
    # seconds), then the item's shortcut; the box takes some 16 seconds
    # to draw
    m="$m;$((t + 20)):sendkey $key;$((t + 30)):sendkey $fkey"
    t=$((t + 40))
fi
GEOSRUN_MONITOR=$m GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
GEOSRUN_TIMEOUT=$((t + 14)) GEOSRUN_KEEP=$work/run \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/system/sysappl/manager.geo" >"$work/geosrun.log" 2>&1 || true
cp "$work/run/screen.png" "$shots/gmref-$what.png"

(cd "$build" && GEOMANAGER_SHOT=$work/port%d.ppm GEOMANAGER_SHOT_AT=$at \
    GEOS_AUDIO=null ctest -R '^app.geomanager$' >/dev/null) || true
magick "$work/port$at.ppm" "$shots/gmport-$what.png"
magick "$shots/gmref-$what.png" "$shots/gmport-$what.png" +append \
    "$shots/gmcmp-$what.png"
if [ "$what" != folder ]; then
    d=$(magick compare -metric AE -fuzz 3% "$shots/gmref-$what.png" \
	"$shots/gmport-$what.png" null: 2>&1) || true
    echo "screen: $d pixels differ"
    echo "$shots/gmcmp-$what.png"
    exit 0
fi
magick "$shots/gmref-$what.png" -crop 600x60+10+66 +repage "$work/a.png"
magick "$shots/gmport-$what.png" -crop 600x60+10+66 +repage "$work/b.png"
echo "folder content: $(magick compare -metric AE -fuzz 3% "$work/a.png" "$work/b.png" null: 2>&1) pixels differ"
echo "$shots/gmcmp-$what.png"
