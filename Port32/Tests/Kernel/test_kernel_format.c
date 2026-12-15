/*
 * test_kernel_format.c -- DiskFormat on a floppy drive (Library/Kernel/
 * Format, Port32/ABI.md section 13f).
 *
 * dos32 with the image of Port32/tools/floppyimg.sh as DOS drive A:
 * (DOSRUN_FLOPPY; 1.44M, made by mkfs.fat with the label OLDLABEL and a
 * file OLD.TXT).  Drive A is added as a floppy drive (FSDAddFloppyDrive):
 * removable, 3.5", 1.44M, taking 720K too.  DiskFormat of 1.44M must
 * report 2847 good clusters and none bad, give the progress up to 100,
 * erase OLD.TXT and leave the label; then a file is written to the new
 * disk and read back.  A callback that cancels stops the format
 * (FMT_ABORTED).  The image is then checked on the host (floppyimg.sh
 * check: fsck.fat, mdir, minfo).
 *
 * Elsewhere (the other hosts have no floppies) no drive can be formatted:
 * the top directory, and a drive of another host directory.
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

static word pcts[400], npct;
static word cancelAt;

static Boolean Progress(word pct)
{
    if (npct < sizeof(pcts) / sizeof(pcts[0]))
	pcts[npct++] = pct;
    return cancelAt && pct >= cancelAt;
}

#ifdef GEOS_HOST_DOS32
static Boolean Exists(const char *path)
{
    ghal_fs_info info;

    return ghal_fs_stat(path, &info) == GHAL_OK;
}

static Boolean Put(const char *path, const char *text)
{
    ghal_file *f;
    size_t done;
    Boolean ok;

    if (ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
			   GHAL_FS_TRUNCATE, &f) != GHAL_OK)
	return FALSE;
    ok = ghal_fs_write(f, text, strlen(text), &done) == GHAL_OK &&
	 done == strlen(text);
    ghal_fs_close(f);
    return ok;
}

static Boolean Is(const char *path, const char *text)
{
    ghal_file *f;
    char buf[64];
    size_t n = 0;

    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return FALSE;
    ghal_fs_read(f, buf, sizeof(buf) - 1, &n);
    ghal_fs_close(f);
    buf[n] = 0;
    return !strcmp(buf, text);
}
#endif

int main(int argc, char **argv)
{
    dword good = 7, bad = 7;
    FormatError e;

    (void) argc; (void) argv;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    KernelThreadInit(PRIORITY_STANDARD);

#ifdef GEOS_HOST_DOS32
    CHECK(FSDAddFloppyDrive(0, "A:"));
    {
	FSDDrive *d = FSDDriveOf(0);

	CHECK(d && FSDFloppyLetter(d) == 0);
	CHECK(DriveGetStatus(0) ==
	      (DS_PRESENT | DS_MEDIA_REMOVABLE | DRIVE_3_5));
	CHECK(DriveGetDefaultMedia(0) == MEDIA_1M44);
	CHECK(DriveTestMediaSupport(0, MEDIA_1M44));
	CHECK(DriveTestMediaSupport(0, MEDIA_720K));
	CHECK(!DriveTestMediaSupport(0, MEDIA_1M2));
	CHECK(DriveGetExtStatus(0) & DES_FORMATTABLE);
    }
    /* C: is no floppy */
    CHECK(!FSDAddFloppyDrive(1, "C:"));

    CHECK(Exists("A:\\OLD.TXT"));
    CHECK(DiskFormat(0, MEDIA_1M2, 0, &good, &bad, 0, "x", Progress) ==
	  FMT_ERR_DRIVE_CANNOT_SUPPORT_GIVEN_FORMAT);
    CHECK(DiskFormat(9, MEDIA_1M44, 0, &good, &bad, 0, "x", Progress) ==
	  FMT_ERR_INVALID_DRIVE_SPECIFIED);
    CHECK(Exists("A:\\OLD.TXT"));

    /* cancelled half way: the format stops */
    npct = 0;
    cancelAt = 50;
    e = DiskFormat(0, MEDIA_1M44, DFF_CALLBACK_PCT_DONE, &good, &bad, 0,
		   "ABORTED", Progress);
    CHECK(e == FMT_ABORTED);
    CHECK(good == 0 && bad == 0);
    CHECK(npct > 2 && pcts[npct - 1] >= 50 && pcts[npct - 1] < 100);

    /* the whole format */
    npct = 0;
    cancelAt = 0;
    e = DiskFormat(0, MEDIA_1M44, DFF_CALLBACK_PCT_DONE, &good, &bad, 0,
		   "geosfmt", Progress);
    CHECK(e == FMT_DONE);
    CHECK(good == 2847UL * 512 && bad == 0);
    CHECK(npct == 161 && pcts[0] == 0 && pcts[npct - 1] == 100);
    {
	word i;

	for (i = 1; i < npct; i++)
	    CHECK(pcts[i] >= pcts[i - 1]);
    }
    /* a new disk: the old file is gone, a new one can be written */
    CHECK(!Exists("A:\\OLD.TXT"));
    CHECK(Put("A:\\NEW.TXT", "formatted by GEOS"));
    CHECK(Is("A:\\NEW.TXT", "formatted by GEOS"));
#else
    CHECK(FSDInitDrive(2, "C", DS_PRESENT | DRIVE_FIXED, MEDIA_FIXED_DISK,
		       &hostFSDriver, HostFSDriveData(".")));
    CHECK(FSDFloppyLetter(FSDDriveOf(2)) < 0);
    CHECK(!FSDAddFloppyDrive(0, "A:"));
    e = DiskFormat(2, MEDIA_1M44, 0, &good, &bad, 0, "x", Progress);
    CHECK(e == FMT_ERR_DRIVE_CANNOT_BE_FORMATTED);
    CHECK(good == 0 && bad == 0);
    CHECK(DiskFormat(9, MEDIA_1M44, 0, &good, &bad, 0, "x", Progress) ==
	  FMT_ERR_INVALID_DRIVE_SPECIFIED);
#endif
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
