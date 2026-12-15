/*
 * test_kernel_diskcopy.c -- DiskCopy between two floppy drives
 * (Library/Kernel/Diskcopy, Port32/ABI.md section 13f).
 *
 * dos32 with two images (DOSRUN_FLOPPY, DOSRUN_FLOPPY_B of dosrun.sh) as
 * the DOS drives A: and B:, both 1.44M: A holds files (floppyimg.sh
 * data), B was formatted (floppyimg.sh prepare) or, with the argument
 * "blank", is zeros.  DiskCopy(A, B) asks for the disks, has the
 * destruction of a formatted B verified (not of a blank one: it is
 * formatted first, with progress), reports the reading and writing up to
 * 100 percent, and a callback that cancels stops it.  The host then
 * checks that B is A, except the volume ID (floppyimg.sh same), and clean
 * (fsck.fat).
 *
 * Elsewhere no drive supports a disk copy.
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"
#include <Internal/fsDriver.h>
#include <disk.h>

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static int seen[8], last[8];
static word order[64], norder;
static int cancelOn = -1;
static word cancelAfter;

static Boolean Callback(DiskCopyCallback code, DiskHandle disk, word param)
{
    (void) disk;
    seen[code]++;
    last[code] = param;
    if (norder < sizeof(order) / sizeof(order[0]) &&
	(!norder || order[norder - 1] != code))
	order[norder++] = code;
    if ((int) code == cancelOn && param >= cancelAfter)
	return TRUE;
    return FALSE;
}

int main(int argc, char **argv)
{
    DiskCopyError e;
    int blank = argc > 1 && !strcmp(argv[1], "blank");

    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    KernelThreadInit(PRIORITY_STANDARD);

#ifdef GEOS_HOST_DOS32
    CHECK(FSDAddFloppyDrive(0, "A:"));
    CHECK(FSDAddFloppyDrive(1, "B:"));
    /* C: is no floppy: no copy */
    CHECK(FSDInitDrive(2, "C", DS_PRESENT | DRIVE_FIXED, MEDIA_FIXED_DISK,
		       &hostFSDriver, HostFSDriveData(".")));
    CHECK(DiskCopy(2, 1, 0, Callback) ==
	  ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    CHECK(DiskCopy(0, 2, 0, Callback) ==
	  ERR_DEST_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    CHECK(DiskCopy(9, 1, 0, Callback) == ERR_INVALID_SOURCE_DRIVE);
    CHECK(DiskCopy(0, 9, 0, Callback) == ERR_INVALID_DEST_DRIVE);

    /* the source disk is not asked for when the copy is refused */
    CHECK(seen[DCC_GET_SOURCE_DISK] == 0);

    /* cancelled while reading */
    cancelOn = DCC_REPORT_READ_PCT;
    cancelAfter = 30;
    e = DiskCopy(0, 1, 0, Callback);
    CHECK(e == ERR_OPERATION_CANCELLED);
    CHECK(seen[DCC_REPORT_WRITE_PCT] == 0);
    CHECK(seen[DCC_GET_DEST_DISK] == 0);

    /* the copy */
    memset(seen, 0, sizeof(seen));
    norder = 0;
    cancelOn = -1;
    e = DiskCopy(0, 1, 0, Callback);
    CHECK(e == 0);
    CHECK(seen[DCC_GET_SOURCE_DISK] == 1 && seen[DCC_GET_DEST_DISK] == 1);
    CHECK(seen[DCC_REPORT_NUM_SWAPS] == 0);	/* two drives */
    CHECK(seen[DCC_REPORT_READ_PCT] == 160 && last[DCC_REPORT_READ_PCT] == 100);
    CHECK(seen[DCC_REPORT_WRITE_PCT] == 160 &&
	  last[DCC_REPORT_WRITE_PCT] == 100);
    if (blank) {
	CHECK(seen[DCC_VERIFY_DEST_DESTRUCTION] == 0);
	CHECK(seen[DCC_REPORT_FORMAT_PCT] == 161 &&
	      last[DCC_REPORT_FORMAT_PCT] == 100);
    } else {
	CHECK(seen[DCC_VERIFY_DEST_DESTRUCTION] == 1);
	CHECK(seen[DCC_REPORT_FORMAT_PCT] == 0);
    }
    /* source, (verify), read, dest, write ... in this order */
    CHECK(order[0] == DCC_GET_SOURCE_DISK);
#else
    CHECK(FSDInitDrive(2, "C", DS_PRESENT | DRIVE_FIXED, MEDIA_FIXED_DISK,
		       &hostFSDriver, HostFSDriveData(".")));
    e = DiskCopy(2, 2, 0, Callback);
    CHECK(e == ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    CHECK(DiskCopy(9, 2, 0, Callback) == ERR_INVALID_SOURCE_DRIVE);
    CHECK(seen[DCC_GET_SOURCE_DISK] == 0);
    (void) blank;
    (void) cancelOn; (void) cancelAfter; (void) order; (void) norder;
#endif
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
