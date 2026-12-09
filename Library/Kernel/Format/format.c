/*
 * format.c -- DiskFormat (after format.asm).
 *
 * Port32: no DiskFormat yet.  The asm formatted floppies and partitions
 * through BIOS and DOS IOCTL calls (formatInit, formatLow, formatIoctl);
 * the HostFS drives of the 32-bit hosts are host directories, which
 * cannot be formatted, and the removable media of GonWare are not
 * there yet.  So every drive cannot be formatted.
 */
#include "kernelC.h"
#include <disk.h>

FormatError
DiskFormat(word driveNumber, MediaType media, DiskFormatFlags flags,
	   dword *goodClusters, dword *badClusters, DiskHandle disk,
	   char *volumeName, Boolean (*callback)(word percentDone))
{
    (void) driveNumber; (void) media; (void) flags; (void) disk;
    (void) volumeName; (void) callback;
    if (goodClusters)
	*goodClusters = 0;
    if (badClusters)
	*badClusters = 0;
    ThreadSetError(FMT_ERR_DRIVE_CANNOT_BE_FORMATTED);
    return FMT_ERR_DRIVE_CANNOT_BE_FORMATTED;
}
