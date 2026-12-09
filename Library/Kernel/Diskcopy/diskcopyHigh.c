/*
 * diskcopyHigh.c -- DiskCopy (after diskcopyHigh.asm).
 *
 * Port32: no DiskCopy yet.  The asm copied floppies track by track
 * through the FS driver's disk lock and BIOS/IOCTL access; the HostFS
 * drives of the 32-bit hosts are host directories, not disks a track
 * copy could read, and the removable media of GonWare are not there
 * yet.  So no drive supports a disk copy.
 */
#include "kernelC.h"
#include <disk.h>

DiskCopyError
DiskCopy(byte source, byte dest, DiskCopyFlags flags,
	 Boolean (*callback)(DiskCopyCallback code, DiskHandle disk,
			     word param))
{
    (void) dest; (void) flags; (void) callback; (void) source;
    ThreadSetError(ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    return ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY;
}
