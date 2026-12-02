#!/bin/sh
# uiboot-shot.sh -- a screenshot of the UI as library.ui.boot draws it
# (Motif, uiboot's primary and document windows), read back from the
# display after a step of the test, on an X server of its own
# (geos-xserver.sh, Xvfb).
#
#   uiboot-shot.sh [-at step[,step...] | -at all | -ref variant]
#                  [build dir] [out.png]
#
# Default: after the last step, build, Local/shots/uiboot.png.  With
# several steps (or all that have a shot) one run gives out-STEP.png for
# each.  Needs ImageMagick (magick) for the PNG.
set -eu

top=$(cd "$(dirname "$0")/../.." && pwd)
at=
if [ "${1:-}" = -at ]; then at=$2; shift 2; fi
# -ref variant: the reference mode (the objects as they come up, the
# product's font size), to compare with uiref-gen.py's application
if [ "${1:-}" = -ref ]; then export UIBOOT_REF=$2; shift 2; fi
build=${1:-$top/build}
out=${2:-$top/Local/shots/uiboot.png}
mkdir -p "$(dirname "$out")"
case ${at:-65} in
*,*|all)
    base=${out%.png}
    UIBOOT_SHOT=$base-%d.ppm UIBOOT_SHOT_AT=$at \
	"$top/Port32/tools/geos-xserver.sh" -geometry 640x480 \
	"$build/Port32/Tests/test_ui_boot" >/dev/null || true
    for ppm in "$base"-*.ppm; do
	[ -f "$ppm" ] || continue
	magick "$ppm" "${ppm%.ppm}.png"
	rm -f "$ppm"
	echo "${ppm%.ppm}.png"
    done
    ;;
*)
    ppm=${out%.png}.ppm
    UIBOOT_SHOT=$ppm UIBOOT_SHOT_AT=${at:-65} \
	"$top/Port32/tools/geos-xserver.sh" -geometry 640x480 \
	"$build/Port32/Tests/test_ui_boot" >/dev/null
    magick "$ppm" "$out"
    rm -f "$ppm"
    echo "$out"
    ;;
esac
