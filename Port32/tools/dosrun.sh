#!/bin/sh
# dosrun.sh -- run a DOS program headless and return its exit code.
#
# Used as CMAKE_CROSSCOMPILING_EMULATOR for GEOS_HOST=dos32, so ctest can run
# the DOS test binaries.  The program runs as T.EXE; its standard output is
# printed, its exit code (errorlevel) is returned.
#
#   dosrun.sh PROGRAM.EXE [ARGS...]
#
# Two engines:
#
#   qemu-hd if DOSRUN_BASE_IMG names a hard disk image made by mkdosbase.sh
#           (complete DOS with HIMEM, EMM386, mouse driver ...).  It boots
#           read-only (QEMU snapshot); the program and its results go over a
#           second disk D:, which C:\AUTOEXEC.BAT calls (D:\RUN.BAT).
#   qemu    if DOSRUN_BOOT_IMG names a bootable DOS floppy image (e.g.
#           MS-DOS 7.1 disk 1).  Only IO.SYS, MSDOS.SYS and COMMAND.COM
#           and the boot sector are taken from it; the program runs on real
#           DOS in qemu-system-i386 (KVM if available) with SeaBIOS, a real
#           8253/8259 model and no DOS emulation.  Closest to hardware.
#   dosbox  otherwise: DOSBox-X headless, with its built-in DOS.
#
# An argument that is a directory of the host (a test's data) is copied
# to the DOS disk as D1, D2 ... and the program gets that DOS path; its
# files need DOS 8.3 names.
#
# DOSRUN_TREE=<dir> (qemu-hd only): a whole tree, as a GEOS top, goes
# to D:\TREE; PROGRAM is then the name of a program in it, which runs
# with D:\TREE as the current directory; afterwards the tree on the disk
# is copied back over <dir> (what the program wrote).  The disk is made
# big enough.  DOSRUN_MEM: the megabytes of the machine (default 32).
#
# DOSRUN_FLOPPY=<img> [DOSRUN_FLOPPY_B=<img>] (qemu-hd): raw floppy images
# as drives A: (and B:), written by the program; check them afterwards on
# the host (fsck.fat, mdir).
#
# GEOS_AUDIO goes to DOS as it is (ctest sets "null").  DOSRUN_SB16=1 (qemu
# engines): a Sound Blaster 16 at 220h, line 5, DMA 1 and 5, and an
# OPL2 (adlib) for its FM, with BLASTER set; their audio backend is
# none, so nothing reaches the host.
# DOSRUN_BLASTER replaces that BLASTER, DOSRUN_SB16_VERSION the DSP
# version (e.g. 0x302: a Sound Blaster Pro's 8-bit commands).
#
# DOSRUN_ENGINE=qemu-hd|qemu|dosbox forces one, DOSRUN_QEMU_ACCEL=kvm|tcg the qemu
# accelerator.  DOSRUN_TIMEOUT (seconds, default
# 120). A run that KVM stops with an internal error (its emulation
# failed, now and then at a DJGPP stub's first DPMI call) is run once
# more. No DOS files are part of this repository; bring your own image.
set -eu
[ $# -ge 1 ] || { echo "usage: $0 program.exe [args...]" >&2; exit 2; }
prog=$1; shift

engine=${DOSRUN_ENGINE:-}
if [ -z "$engine" ]; then
    if [ -n "${DOSRUN_BASE_IMG:-}" ]; then engine=qemu-hd
    elif [ -n "${DOSRUN_BOOT_IMG:-}" ]; then engine=qemu
    else engine=dosbox; fi
fi

# the Sound Blaster 16 (never to the host's speakers: audio backend none)
sb16=""
if [ -n "${DOSRUN_SB16:-}" ]; then
    sb16="-audiodev none,id=dosrunsnd -device sb16,audiodev=dosrunsnd"
    if [ -n "${DOSRUN_SB16_VERSION:-}" ]; then
        sb16="$sb16,version=$((DOSRUN_SB16_VERSION))"
    fi
    # its FM chip: an OPL2 at 220h (base + 8, 9 as the card's) and 388h
    sb16="$sb16 -device adlib,audiodev=dosrunsnd"
fi

# floppy images as the DOS drives A: and B: (DOSRUN_FLOPPY, DOSRUN_FLOPPY_B;
# qemu-hd): raw images the test may format and write, for DiskFormat and
# DiskCopy.  They are the caller's files, no snapshot.
floppy=""
[ -z "${DOSRUN_FLOPPY:-}" ] || floppy="-drive file=$DOSRUN_FLOPPY,if=floppy,index=0,format=raw"
[ -z "${DOSRUN_FLOPPY_B:-}" ] || floppy="$floppy -drive file=$DOSRUN_FLOPPY_B,if=floppy,index=1,format=raw"

work=$(mktemp -d "${TMPDIR:-/tmp}/dosrun.XXXXXX")
trap 'rm -rf "$work"' EXIT

# RUN.BAT: run the program, map the errorlevel back to a number (DOS has no
# $?), write it to RC.TXT.  $1 = command to run at the end (or empty),
# $2 = drive prefix of the files (e.g. "D:\\", default current dir).
write_batch() {
    p=${2:-}
    {
        printf '@echo off\r\n'
        # DOS/32A: no warning 9004 when no mouse driver is loaded
        printf 'set DOS32A=/NOWARN:9004\r\n'
        printf 'set GEOS_STDERR_STDOUT=1\r\n'
        if [ -n "${GEOS_FAULT_DEBUG:-}" ]; then
            printf 'set GEOS_FAULT_DEBUG=1\r\n'
        fi
        if [ -n "${GEOS_AUDIO:-}" ]; then
            printf 'set GEOS_AUDIO=%s\r\n' "$GEOS_AUDIO"
        fi
        if [ -n "${DOSRUN_SB16:-}" ]; then
            printf 'set BLASTER=%s\r\n' "${DOSRUN_BLASTER:-A220 I5 D1 H5 T6}"
        fi
        if [ -n "${DOSRUN_TREE:-}" ]; then
            printf 'D:\r\ncd \\TREE\r\n%s %s > %sOUT.TXT\r\n' \
                "$prog_name" "$ARGS" "$p"
        else
            printf '%sT.EXE %s > %sOUT.TXT\r\n' "$p" "$ARGS" "$p"
        fi
        i=255
        while [ $i -ge 1 ]; do
            printf 'if errorlevel %d goto e%d\r\n' $i $i
            i=$((i - 1))
        done
        printf 'echo 0> %sRC.TXT\r\ngoto end\r\n' "$p"
        i=255
        while [ $i -ge 1 ]; do
            printf ':e%d\r\necho %d> %sRC.TXT\r\ngoto end\r\n' $i $i "$p"
            i=$((i - 1))
        done
        printf ':end\r\n%s\r\n' "$1"
    }
}
# the arguments with the data directories copied to $work/D1 ...;
# $1 = drive prefix of the files on DOS
dirs=""
map_args() {
    ARGS=""
    n=0
    for a in $ORIG_ARGS; do
        if [ -d "$a" ]; then
            n=$((n + 1))
            rm -rf "$work/D$n"
            cp -r "$a" "$work/D$n"
            dirs="$dirs $work/D$n"
            a="${1}D$n"
        fi
        ARGS="${ARGS:+$ARGS }$a"
    done
}
ORIG_ARGS="$*"
ARGS="$*"
prog_name=$(basename "$prog" | tr a-z A-Z)
if [ -n "${DOSRUN_TREE:-}" ]; then
    [ -d "$DOSRUN_TREE" ] || { echo "dosrun: no tree $DOSRUN_TREE" >&2; exit 2; }
    [ "$engine" = qemu-hd ] || { echo "dosrun: DOSRUN_TREE needs qemu-hd" >&2; exit 2; }
fi

case $engine in
dosbox)
    command -v dosbox-x >/dev/null || { echo "dosrun: dosbox-x not found" >&2; exit 2; }
    cp "$prog" "$work/T.EXE"
    map_args ""
    write_batch "" > "$work/RUN.BAT"
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout "${DOSRUN_TIMEOUT:-120}" dosbox-x -silent -nogui -nomenu \
            -c "mount c \"$work\"" -c "c:" -c "RUN.BAT" -c "exit" \
            > "$work/engine.log" 2>&1 || true
    out="$work/OUT.TXT"; rc="$work/RC.TXT"
    ;;
qemu-hd)
    base=${DOSRUN_BASE_IMG:?set DOSRUN_BASE_IMG to an image made by mkdosbase.sh}
    for t in qemu-system-i386 mcopy sfdisk mkfs.fat; do
        command -v $t >/dev/null || { echo "dosrun: $t not found" >&2; exit 2; }
    done
    export MTOOLS_SKIP_CHECK=1
    x="$work/x.img"
    size=32
    if [ -n "${DOSRUN_TREE:-}" ]; then
        size=$(( $(du -sm "$DOSRUN_TREE" | cut -f1) * 2 + 32 ))
    fi
    truncate -s ${size}M "$x"
    printf 'label: dos\nstart=63, type=6\n' | sfdisk -q "$x"
    mkfs.fat -F 16 -n DOSRUN --offset 63 -h 63 "$x" >/dev/null
    printf '\260\000\346\364\353\376' > "$work/QEXIT.COM"
    map_args 'D:\'
    write_batch 'D:\QEXIT.COM' 'D:\' > "$work/RUN.BAT"
    if [ -n "${DOSRUN_TREE:-}" ]; then
        mcopy -i "$x@@32256" "$work/QEXIT.COM" "$work/RUN.BAT" ::
        mmd -i "$x@@32256" ::TREE
        mcopy -s -i "$x@@32256" "$DOSRUN_TREE"/* ::TREE
    else
        cp "$prog" "$work/T.EXE"
        mcopy -i "$x@@32256" "$work/T.EXE" "$work/QEXIT.COM" "$work/RUN.BAT" ::
    fi
    for d in $dirs; do
        mcopy -s -i "$x@@32256" "$d" ::
    done
    accel=${DOSRUN_QEMU_ACCEL:-}
    if [ -z "$accel" ]; then
        accel=tcg
        [ -w /dev/kvm ] && accel=kvm
    fi
    timeout "${DOSRUN_TIMEOUT:-120}" qemu-system-i386 -accel "$accel" \
        -m "${DOSRUN_MEM:-32}" -display none -monitor none -serial none \
        -parallel none $sb16 $floppy \
        -drive "file=$base,if=ide,index=0,format=raw,snapshot=on" \
        -drive "file=$x,if=ide,index=1,format=raw" -boot c -no-reboot \
        -device isa-debug-exit,iobase=0xf4,iosize=0x01 \
        > "$work/engine.log" 2>&1 || true
    mcopy -i "$x@@32256" ::OUT.TXT "$work/OUT.TXT" 2>/dev/null || true
    mcopy -i "$x@@32256" ::RC.TXT "$work/RC.TXT" 2>/dev/null || true
    if [ -n "${DOSRUN_TREE:-}" ]; then
        mcopy -s -o -n -i "$x@@32256" '::TREE/*' "$DOSRUN_TREE"/ \
            2>/dev/null || true
    fi
    out="$work/OUT.TXT"; rc="$work/RC.TXT"
    ;;
qemu)
    boot=${DOSRUN_BOOT_IMG:?set DOSRUN_BOOT_IMG to a bootable DOS floppy image}
    for t in qemu-system-i386 mcopy mdel mattrib; do
        command -v $t >/dev/null || { echo "dosrun: $t not found" >&2; exit 2; }
    done
    img="$work/disk.img"
    cp "$boot" "$img"
    chmod u+w "$img"
    export MTOOLS_SKIP_CHECK=1
    # keep only the boot sector and the system files
    mattrib -i "$img" -r -s -h '::*.*' >/dev/null 2>&1 || true
    for f in $(mdir -i "$img" -a -b :: 2>/dev/null | sed 's|^::/||'); do
        case $(echo "$f" | tr a-z A-Z) in
            IO.SYS|MSDOS.SYS|COMMAND.COM) ;;
            *) mdeltree -i "$img" "::$f" >/dev/null 2>&1 || mdel -i "$img" "::$f" >/dev/null 2>&1 || true ;;
        esac
    done
    mattrib -i "$img" +r +s +h ::IO.SYS ::MSDOS.SYS >/dev/null 2>&1 || true
    # QEXIT.COM: mov al,0 / out 0f4h,al / jmp $ -> isa-debug-exit ends qemu
    printf '\260\000\346\364\353\376' > "$work/QEXIT.COM"
    printf '\r\n' > "$work/CONFIG.SYS"
    map_args ""
    write_batch "QEXIT.COM" > "$work/AUTOEXEC.BAT"
    cp "$prog" "$work/T.EXE"
    mcopy -i "$img" -o "$work/T.EXE" "$work/QEXIT.COM" "$work/CONFIG.SYS" \
        "$work/AUTOEXEC.BAT" :: || { echo "dosrun: image too small for $prog" >&2; exit 2; }
    for d in $dirs; do
        mcopy -s -i "$img" "$d" :: || { echo "dosrun: image too small for $d" >&2; exit 2; }
    done
    accel=${DOSRUN_QEMU_ACCEL:-}
    if [ -z "$accel" ]; then
        accel=tcg
        [ -w /dev/kvm ] && accel=kvm
    fi
    timeout "${DOSRUN_TIMEOUT:-120}" qemu-system-i386 -accel "$accel" \
        -m 32 -display none -monitor none -serial none -parallel none \
        $sb16 \
        -drive "file=$img,if=floppy,format=raw" -boot a -no-reboot \
        -device isa-debug-exit,iobase=0xf4,iosize=0x01 \
        > "$work/engine.log" 2>&1 || true
    mcopy -i "$img" ::OUT.TXT "$work/OUT.TXT" 2>/dev/null || true
    mcopy -i "$img" ::RC.TXT "$work/RC.TXT" 2>/dev/null || true
    out="$work/OUT.TXT"; rc="$work/RC.TXT"
    ;;
*)
    echo "dosrun: unknown DOSRUN_ENGINE '$engine'" >&2; exit 2 ;;
esac

[ -f "$out" ] && tr -d '\r' < "$out"
if [ ! -f "$rc" ]; then
    # KVM failed to emulate an instruction of the guest ("KVM internal
    # error", seen now and then at the first DPMI call of a DJGPP
    # program's stub): qemu stops the machine and waits for the timeout.
    # That is the host's, not the program's; once more (not for a tree,
    # which the program may have changed).
    if grep -q "KVM internal error" "$work/engine.log" 2>/dev/null; then
        echo "dosrun: KVM internal error (the host's emulation, not the" \
             "program):" >&2
        grep -A1 "KVM internal error" "$work/engine.log" >&2
        if [ -z "${DOSRUN_KVM_RETRIED:-}" ] && [ -z "${DOSRUN_TREE:-}" ]; then
            echo "dosrun: running it once more" >&2
            rm -rf "$work"
            trap - EXIT
            DOSRUN_KVM_RETRIED=1 exec sh "$0" "$prog" "$@"
        fi
    fi
    echo "dosrun: program did not finish under $engine (timeout or crash); log:" >&2
    tail -20 "$work/engine.log" >&2
    exit 125
fi
code=$(tr -dc '0-9' < "$rc")
[ "$code" = 0 ] || echo "dosrun: program exited with code $code" >&2
exit "$code"
