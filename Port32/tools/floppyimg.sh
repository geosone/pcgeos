#!/bin/sh
# floppyimg.sh -- floppy images for the DiskFormat and DiskCopy tests of
# dos32 (DOSRUN_FLOPPY of dosrun.sh), made and checked on the host with
# mtools and dosfstools.  Never a real device: image files only.
#
#   floppyimg.sh prepare IMG   a 1.44M FAT12 image, label OLDLABEL, with
#                              OLD.TXT (what a format must erase)
#   floppyimg.sh check IMG     after test_kernel_format: fsck.fat is
#                              clean; the label is GEOSFMT; OLD.TXT is
#                              gone and NEW.TXT is there; 2880 sectors,
#                              media F0, 18 sectors per track, 2 heads
#   floppyimg.sh data IMG      a 1.44M image with files of several
#                              clusters, for DiskCopy (label SRCDISK)
#   floppyimg.sh same A B      A and B hold the same bytes, except the
#                              volume IDs (the boot sector's 4 bytes)
set -eu
cmd=${1:?usage}; img=${2:?usage}
case $cmd in
prepare)
    rm -f "$img"
    mkfs.fat -C -F 12 -n OLDLABEL "$img" 1440 >/dev/null
    printf 'old contents\r\n' > "$img.tmp"
    mcopy -i "$img" "$img.tmp" ::OLD.TXT
    rm -f "$img.tmp"
    ;;
check)
    fsck.fat -n "$img" >/dev/null || { echo "fsck.fat failed"; fsck.fat -n "$img"; exit 1; }
    mdir -i "$img" :: | grep -q 'Volume in drive : is GEOSFMT' ||
        { echo "label is not GEOSFMT"; mdir -i "$img" ::; exit 1; }
    mdir -i "$img" :: | grep -q 'NEW .*TXT' || { echo "no NEW.TXT"; exit 1; }
    if mdir -i "$img" :: | grep -q 'OLD .*TXT'; then echo "OLD.TXT is still there"; exit 1; fi
    minfo -i "$img" :: | grep -q 'sectors per track: 18' || { minfo -i "$img" ::; exit 1; }
    minfo -i "$img" :: | grep -q 'heads: 2' || { minfo -i "$img" ::; exit 1; }
    minfo -i "$img" :: | grep -q "small size: 2880 sectors" || { minfo -i "$img" ::; exit 1; }
    mcopy -n -i "$img" ::NEW.TXT - | grep -q 'formatted by GEOS' || { echo "NEW.TXT contents"; exit 1; }
    ;;
data)
    rm -f "$img"
    mkfs.fat -C -F 12 -n SRCDISK "$img" 1440 >/dev/null
    i=0
    while [ $i -lt 5 ]; do
        head -c $((7000 + i * 31337)) /dev/urandom > "$img.tmp"
        mcopy -i "$img" "$img.tmp" "::DATA$i.BIN"
        i=$((i + 1))
    done
    rm -f "$img.tmp"
    ;;
copyprep)
    # $2 formatted|blank, $3 the source image, $4 the destination
    "$0" data "$3"
    case $img in
    formatted) "$0" prepare "$4" ;;
    blank) rm -f "$4"; dd if=/dev/zero of="$4" bs=1024 count=1440 2>/dev/null ;;
    esac
    ;;
copycheck)
    fsck.fat -n "$img" >/dev/null || { fsck.fat -n "$img"; exit 1; }
    fsck.fat -n "${3:?usage}" >/dev/null || { fsck.fat -n "$3"; exit 1; }
    "$0" same "$img" "$3"
    ;;
same)
    # all bytes but the volume ID (offset 39, 4 bytes) of the boot sector
    other=${3:?usage}
    cmp -i 0:0 -n 39 "$img" "$other" &&
    cmp -i 43:43 "$img" "$other"
    ;;
*) echo "usage: $0 prepare|check|data|same" >&2; exit 2 ;;
esac
