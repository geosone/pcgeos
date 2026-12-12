#!/bin/bash
# 86box-run.sh -- run GEOS on DOS on an emulated PC of the late 90s
# (86Box), headless, and take screenshots.
#
#   86box-run.sh ref  [TARGET_DIR]   the 16-bit GEOS (default
#                                    Local/gbuild/localpc/ensemble)
#   86box-run.sh port [BUILD_DIR]    the port, the run tree of a dos32
#                                    build (default build-djgpp)
#
# The machine: an Intel 440BX board (p3bf, Pentium II 300), 64 MB, a PS/2
# keyboard and mouse, an S3 ViRGE/DX (VBE 2.0 with a linear frame
# buffer), a Sound Blaster 16 at 220h, IRQ 5, DMA 1 and 5, COM1 to the
# automation socket.  C: is the DOS of the DOS base image
# (DOSRUN_BASE_IMG, default Local/dosbase.img, see mkdosbase.sh: MS-DOS
# with HIMEM, EMM386 and MOUSE.EXE), with FILES=200: the 16-bit GEOS
# opens more files than the 40 of the image.  D: holds the GEOS tree as
# D:\GEOS; the base image's AUTOEXEC.BAT calls D:\RUN.BAT, which writes
# "B86 START" and "B86 END <errorlevel>" to COM1 around GEOS.
#
#   ref:  the target as geosrun.sh adapts it for a plain PC: no host
#         file system, the generic mouse driver over MOUSE.EXE; HDPMI16
#         from the target, then LOADER.EXE.  The rest of its geos.ini
#         stays (VESA 1024x768 64K, Sound Blaster, the desktop).
#   port: `cmake --install BUILD --component runtree` (Loader/
#         CMakeLists.txt), then GEOS.EXE; its standard output goes to
#         D:\GEOS\GEOSOUT.TXT and is printed afterwards.
#
# 86Box (with -D AUTOMATION=ON) runs held on an X server of its own
# (Xvfb, never the desktop) and only as far as this script steps it, in
# emulated time; its sound goes nowhere (muted, OpenAL's null driver,
# SDL's dummy driver).  The VM directory is Local/86box/<mode> (B86_DIR);
# each run starts from fresh disks, the last run's files stay there:
# shot-<sec>.png, screen.txt (the text screen at the end, if in text
# mode), serial.txt (COM1), GEOSOUT.TXT (port), emulator.log, d.img.
#
# Environment:
#   B86_SECONDS   emulated seconds to run at most (default 120); the run
#                 also ends 3 s after "B86 END"
#   B86_SHOTS     seconds to take a screenshot at, comma separated
#                 (default: only at the end, shot-end.png)
#   B86_KEYS      keys at given seconds: "SEC:CODE CODE ...;SEC:..." with
#                 set-1 make codes (0x100 + code for E0 keys), each
#                 pressed and released in turn, e.g. "60:0x1c" (Enter)
#   B86_MOUSE     mouse at given seconds: "SEC:DX DY BUTTONS;..."
#   B86_EXEC      ref: execOnStartup of geos.ini (long names separated by
#                 ","; default the target's)
#   B86_INI       a geos.ini to use instead (ref and port)
#   B86_GFX       86Box video card (default virge_dx_pci)
#   B86_MEM       RAM in KB (default 65536)
#   BOX, ROMDIR   the 86Box program and its ROMs
set -euo pipefail

mode=${1:-}
case $mode in
ref|port) ;;
*) echo "usage: $0 ref [TARGET_DIR] | port [BUILD_DIR]" >&2; exit 2 ;;
esac
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../.." && pwd)
# the main repository's Local/ (worktrees live in Local/<name>)
main=$(cd "$(git -C "$src" rev-parse --git-common-dir)/.." && pwd)
BOX=${BOX:-$HOME/mars/DOS/86Box/build-zip/src/86Box}
ROMDIR=${ROMDIR:-$HOME/.local/share/86Box/roms}
base=${DOSRUN_BASE_IMG:-$main/Local/dosbase.img}
vm=${B86_DIR:-$main/Local/86box/$mode}
seconds=${B86_SECONDS:-120}
for t in "$BOX" ; do [ -x "$t" ] || { echo "86box-run: no 86Box at $t" >&2; exit 2; }; done
for t in Xvfb socat mcopy mtype sfdisk mkfs.fat xxd; do
    command -v $t >/dev/null || { echo "86box-run: $t not found" >&2; exit 2; }
done
[ -d "$ROMDIR" ] || { echo "86box-run: no ROMs in $ROMDIR" >&2; exit 2; }
[ -f "$base" ] || { echo "86box-run: no DOS base image $base" >&2; exit 2; }
export MTOOLS_SKIP_CHECK=1

mkdir -p "$vm"
if [ -e "$vm/control.sock" ]; then
    echo "86box-run: $vm/control.sock exists (another run?); remove it first" >&2
    exit 1
fi
rm -rf "${vm:?}/tree" "$vm"/shot-*.png "$vm/screen.txt" "$vm/serial.txt" \
       "$vm/GEOSOUT.TXT" "$vm/nvr"
mkdir -p "$vm/tree"

# --- the GEOS tree -----------------------------------------------------
case $mode in
ref)
    target=${2:-$main/Local/gbuild/localpc/ensemble}
    [ -f "$target/loader.exe" ] && [ -f "$target/geos.ini" ] ||
        { echo "86box-run: $target is no 16-bit GEOS target" >&2; exit 2; }
    cp -r "$target"/. "$vm/tree/"
    ini=$vm/tree/geos.ini
    if [ -n "${B86_INI:-}" ]; then
        cp "$B86_INI" "$ini"
    else
        # as geosrun.sh: no "fs = { hostfs.geo }", the generic mouse
        # driver, execOnStartup from B86_EXEC
        tr -d '\r' < "$target/geos.ini" | awk -v exec="${B86_EXEC-__keep__}" '
            function flushblock() { }
            skip && /^}/ { skip = 0; next }
            skip { next }
            /^fs[ \t]*=[ \t]*\{/ { skip = 1; next }
            /^execOnStartup[ \t]*=[ \t]*\{/ && exec != "__keep__" {
                print "execOnStartup = {"
                n = split(exec, a, ",")
                for (i = 1; i <= n; i++) if (a[i] != "") print a[i]
                print "}"
                skip = 1; next
            }
            /^\[/ { inmouse = ($0 == "[mouse]") }
            inmouse && /^\[mouse\]$/ {
                print; print "device = MOUSE.COM or MOUSE.SYS"
                print "driver = genmouse.geo"; print "info = 0"; next
            }
            inmouse { next }
            { print }' | sed 's/$/\r/' > "$ini"
    fi
    run="if exist hdpmi16.exe hdpmi16\r\nloader\r\n"
    ;;
port)
    build=${2:-$src/build-djgpp}
    [ -f "$build/Loader/geos.exe" ] ||
        { echo "86box-run: no Loader/geos.exe in $build" >&2; exit 2; }
    cmake --install "$build" --component runtree --prefix "$vm/tree" >/dev/null
    [ -n "${B86_INI:-}" ] && cp "$B86_INI" "$vm/tree/geos.ini"
    run="geos > GEOSOUT.TXT\r\n"
    ;;
esac

# --- the disks -----------------------------------------------------------
# DOS sees both with 63 sectors and 16 heads (the base image's BPB) and
# the BIOS in CHS ("normal") mode: under 504 MB
cyl() { echo $(( ($1 + 1008 - 1) / 1008 )); }
cp --reflink=auto "$base" "$vm/c.img"
ccyl=$(cyl $(( $(stat -c %s "$vm/c.img") / 512 )))
truncate -s $(( ccyl * 1008 * 512 )) "$vm/c.img"
mtype -i "$vm/c.img@@32256" ::CONFIG.SYS | tr -d '\r' |
    sed 's/^FILES=.*/FILES=200/' | sed 's/$/\r/' > "$vm/CONFIG.SYS"
mcopy -o -i "$vm/c.img@@32256" "$vm/CONFIG.SYS" ::CONFIG.SYS
rm -f "$vm/CONFIG.SYS"

mb=$(( $(du -sm "$vm/tree" | cut -f1) * 2 + 32 ))
[ $mb -le 480 ] || { echo "86box-run: tree too big ($mb MB disk)" >&2; exit 2; }
dsec=$(( $(cyl $(( mb * 2048 ))) * 1008 ))
rm -f "$vm/d.img"
truncate -s $(( dsec * 512 )) "$vm/d.img"
printf 'label: dos\nstart=63, type=6\n' | sfdisk -q "$vm/d.img"
mkfs.fat -F 16 -n GEOS86BOX --offset 63 -h 63 -g 16/63 "$vm/d.img" \
    $(( (dsec - 63) / 2 )) >/dev/null
# SET BLASTER for the Sound Blaster drivers; COM1 at 9600 for the marks
printf '@echo off\r\nSET BLASTER=A220 I5 D1 H5 P330 T6\r\nmode com1:9600,n,8,1 > nul\r\necho B86 START> COM1\r\nD:\r\ncd \\GEOS\r\n'"$run"'if errorlevel 1 goto bad\r\necho B86 END 0> COM1\r\ngoto end\r\n:bad\r\necho B86 END 1> COM1\r\n:end\r\n' \
    > "$vm/RUN.BAT"
mcopy -i "$vm/d.img@@32256" "$vm/RUN.BAT" ::
mmd -i "$vm/d.img@@32256" ::GEOS
mcopy -s -i "$vm/d.img@@32256" "$vm/tree"/* ::GEOS
rm -f "$vm/RUN.BAT"

# --- the machine -------------------------------------------------------
cat > "$vm/86box.cfg" <<CFG
[General]
vid_renderer = qt_software
confirm_exit = 0
sound_muted = 1

[Machine]
machine = p3bf
cpu_family = pentium2_deschutes
cpu_speed = 300000000
cpu_multi = 4.5
cpu_use_dynarec = 1
fpu_type = internal
mem_size = ${B86_MEM:-65536}
time_sync = disabled

[Video]
gfxcard = ${B86_GFX:-virge_dx_pci}

[Input devices]
keyboard_type = keyboard_ps2
mouse_type = ps2

[Sound]
sndcard = sb16

[Ports (COM & LPT)]
serial1_enabled = 1
serial1_device = automation
serial2_enabled = 0
lpt1_enabled = 0

[Hard disks]
hdd_01_parameters = 63, 16, $ccyl, 0, ide
hdd_01_fn = c.img
hdd_01_ide_channel = 0:0
hdd_02_parameters = 63, 16, $(( dsec / 1008 )), 0, ide
hdd_02_fn = d.img
hdd_02_ide_channel = 0:1

[Floppy and CD-ROM drives]
fdd_01_type = 35_2hd
fdd_02_type = none
CFG

# --- run ------------------------------------------------------------------
xpid= vpid=
cleanup() {
    [ -n "${COPROC_PID:-}" ] && kill "$COPROC_PID" 2>/dev/null || true
    if [ -n "$vpid" ]; then kill "$vpid" 2>/dev/null || true; wait "$vpid" 2>/dev/null || true; fi
    if [ -n "$xpid" ]; then kill "$xpid" 2>/dev/null || true; wait "$xpid" 2>/dev/null || true; fi
    rm -f "$vm/control.sock" "$vm/display"
}
trap cleanup EXIT
: > "$vm/display"
Xvfb -displayfd 3 -screen 0 1280x1024x24 -nolisten tcp \
    3>"$vm/display" >"$vm/xvfb.log" 2>&1 &
xpid=$!
for i in $(seq 100); do [ -s "$vm/display" ] && break; sleep 0.1; done
read -r dpy < "$vm/display"
DISPLAY=":$dpy" QT_QPA_PLATFORM=xcb SDL_AUDIODRIVER=dummy ALSOFT_DRIVERS=null \
    "$BOX" -P "$vm" -R "$ROMDIR" -N -L "$vm/emulator.log" \
    --automation "unix:$vm/control.sock" --automation-hold \
    < /dev/null > "$vm/process.log" 2>&1 &
vpid=$!
for i in $(seq 200); do [ -S "$vm/control.sock" ] && break; sleep 0.1; done
[ -S "$vm/control.sock" ] || { echo "86box-run: 86Box did not start (see $vm/process.log)" >&2; exit 1; }
coproc BOXCTL { socat - "UNIX-CONNECT:$vm/control.sock"; }

# one request, its JSON reply in $reply
cmd() {
    printf '%s\n' "$*" >&"${BOXCTL[1]}"
    IFS= read -r -t 600 reply <&"${BOXCTL[0]}" ||
        { echo "86box-run: no reply to '$*'" >&2; exit 1; }
    case $reply in
    *'"ok":true'*) ;;
    *) [ -n "${quiet:-}" ] || echo "86box-run: '$*': $reply" >&2 ;;
    esac
}
field() { printf '%s' "$reply" | sed -n "s/.*\"$1\":\\(\"[^\"]*\"\\|[^,}]*\\).*/\\1/p" | tr -d '"'; }

shot() {
    cmd screenshot "$vm/shot-$1.png"
    echo "86box-run: shot-$1.png at ${2}s ($(field w)x$(field h))"
}
# the text screen (in a text mode) as plain lines
textscreen() {
    rm -f "$vm/screen.txt"
    quiet=1 cmd text
    case $reply in *'"ok":true'*) ;; *) return 0 ;; esac
    printf '%s' "$reply" | sed 's/.*"chars":\[\([^]]*\)\].*/\1/' | tr -d '"' |
        tr ',' '\n' | while read -r row; do
            printf '%s' "$row" | xxd -r -p | tr -c '\040-\176' ' ' | sed 's/ *$//'
            echo
        done > "$vm/screen.txt"
}
serialpos=0
serialtext=
pollserial() {
    cmd serial read 1 $serialpos
    local data
    data=$(field data)
    serialpos=$(field next)
    if [ -n "$data" ]; then
        printf '%s' "$data" | xxd -r -p >> "$vm/serial.txt"
        serialtext=$(tr -d '\r' < "$vm/serial.txt")
    fi
}
due() {	# the actions of a list "SEC:ARGS;..." at second $2
    printf '%s\n' "$1" | tr ';' '\n' | while IFS= read -r a; do
        case $a in "$2:"*) printf '%s\n' "${a#*:}" ;; esac
    done
}

: > "$vm/serial.txt"
cmd status
shots=",${B86_SHOTS:-},"
end=$seconds
t=0
while [ $t -lt $end ]; do
    cmd step 1000
    t=$((t + 1))
    pollserial
    case $shots in *",$t,"*) shot "$t" "$t" ;; esac
    if [ -n "${B86_KEYS:-}" ]; then
        while read -r codes; do
            [ -n "$codes" ] || continue
            for c in $codes; do cmd key down "$c"; cmd key up "$c"; done
        done < <(due "$B86_KEYS" $t)
    fi
    if [ -n "${B86_MOUSE:-}" ]; then
        while read -r m; do
            [ -n "$m" ] && cmd mouse $m
        done < <(due "$B86_MOUSE" $t)
    fi
    # the BIOS stops at its fresh CMOS ("Press F1 to continue"): F1
    if [ -z "$serialtext" ] && [ $((t % 2)) = 0 ]; then
        textscreen
        if grep -q "Press F1 to continue" "$vm/screen.txt" 2>/dev/null; then
            cmd key down 0x3b; cmd key up 0x3b
        fi
    fi
    case $serialtext in
    *"B86 END"*) [ $end -gt $((t + 3)) ] && end=$((t + 3)) ;;
    esac
done
shot end "$t"
# the text screen, if the last frame is one (the BIOS data area keeps the
# text mode through a VESA mode): the size of the last screenshot
rm -f "$vm/screen.txt"
[ "$(field w)" -le 720 ] && [ "$(field h)" -le 400 ] && textscreen
cmd info
printf "%s\n" "$reply" > "$vm/info.json"
# where the processor is at the end (protected mode: cr0, cs, eip),
# five samples 50 ms apart
: > "$vm/regs.json"
for i in 1 2 3 4 5; do
    cmd regs
    printf "%s\n" "$reply" >> "$vm/regs.json"
    cmd step 50
done
cmd quit
wait "$vpid" 2>/dev/null || true
vpid=

if [ "$mode" = port ]; then
    mcopy -o -i "$vm/d.img@@32256" ::GEOS/GEOSOUT.TXT "$vm/GEOSOUT.TXT" 2>/dev/null || true
fi
echo "86box-run: $mode ran ${t}s of emulated time; COM1: $(tr -d '\r' < "$vm/serial.txt" | tr '\n' ' ')"
[ -s "$vm/screen.txt" ] && { echo "--- text screen:"; sed '/^$/d' "$vm/screen.txt"; }
[ -f "$vm/GEOSOUT.TXT" ] && { echo "--- GEOSOUT.TXT:"; tr -d '\r' < "$vm/GEOSOUT.TXT"; }
echo "86box-run: files in $vm"
