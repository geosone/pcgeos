#!/bin/sh
# gameref-cmp.sh -- a game at its start in the original 16-bit GEOS and in
# the C port, side by side (as sbref-cmp.sh the Scrapbook).
#
#   gameref-cmp.sh APP [BUILD]   (APP: msweep pyramid sokoban solitaire hearts bjack)
#
# The original: the ensemble target (Local/gbuild/localpc/ensemble) copied
# to ~/mars/.tmptest/gameref-APP with an empty DOCUMENT folder, the game
# (world/games/<geode>.geo) started by geosrun.sh in QEMU (TCG) at 640x480
# and the screen dumped after GAMEREF_WAIT seconds (default 60).  The
# port: the application's test (app.<name>), step 1 (<VAR>_SHOT).  Results:
# Local/shots/gameref-APP-ref.png (original), -port.png and -cmp.png
# (original left, port right) and the number of differing pixels.  The
# games with a random deal (pyramid, solitaire, hearts, msweep's mines are
# hidden) differ in the cards that were dealt.
#
# Needs DOSRUN_BASE_IMG (default Local/dosbase.img), ImageMagick.
set -eu
app=${1:?usage: gameref-cmp.sh APP [BUILD]}
top=$(cd "$(dirname "$0")/../.." && pwd)
main=$(git -C "$top" worktree list --porcelain | sed -n '1s/^worktree //p')
build=${2:-$top/build-amd64}
: "${DOSRUN_BASE_IMG:=$main/Local/dosbase.img}"
export DOSRUN_BASE_IMG
case $app in
msweep)    geo=msweep;  var=MINE ;;
pyramid)   geo=pyramid; var=PYR ;;
sokoban)   geo=sokoban; var=SOKOBAN ;;
solitaire) geo=soli;    var=SOL ;;
hearts)    geo=hearts;  var=HRT ;;
bjack)     geo=bjack;   var=BJK ;;
*) echo "gameref-cmp: unknown app $app" >&2; exit 2 ;;
esac
shots=$top/Local/shots
work=$HOME/mars/.tmptest/gameref-$app
mkdir -p "$shots"
rm -rf "$work"
mkdir -p "$work"
cp -r "$main/Local/gbuild/localpc/ensemble" "$work/t"
rm -rf "$work/t/document/"*
DOSRUN_QEMU_ACCEL=tcg GEOSRUN_TIMEOUT=${GAMEREF_WAIT:-60} \
GEOSRUN_KEEP=$work/run \
GEOSRUN_VIDEO="VESA Compatible SuperVGA: 640x480 64K-color" \
    "$top/Port32/tools/geosrun.sh" "$work/t" NONE.TXT \
    "$work/t/world/games/$geo.geo" >"$work/geosrun.log" 2>&1 \
    || true
cp "$work/run/screen.png" "$shots/gameref-$app-ref.png"

(cd "$build" && env ${var}_SHOT=$work/port%d.ppm ${var}_SHOT_AT=${GAMEREF_STEP:-1} \
    GEOS_AUDIO=null ctest -R "^app\.$app\$" >/dev/null) || true
magick "$work/port${GAMEREF_STEP:-1}.ppm" "$shots/gameref-$app-port.png"
magick "$shots/gameref-$app-ref.png" "$shots/gameref-$app-port.png" +append \
    "$shots/gameref-$app-cmp.png"
echo "screen: $(magick compare -metric AE -fuzz 6% \
    "$shots/gameref-$app-ref.png" "$shots/gameref-$app-port.png" null: 2>&1) \
pixels differ"
echo "$shots/gameref-$app-cmp.png"
