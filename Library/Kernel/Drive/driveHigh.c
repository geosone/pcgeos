/*
 * driveHigh.c -- the drive API (after driveHigh.asm and driveC.asm), on
 * the drive table of FSD/fsdDrive.c.
 *
 * Not yet: drive locks.
 */
#include "kernelC.h"
#include <Internal/fsDriver.h>

#include <string.h>

word DriveGetStatus(word driveNumber)
{
    FSDDrive *d = FSDDriveOf(driveNumber);

    return d ? d->FDR_status : 0;
}

word DriveGetExtStatus(word driveNumber)
{
    FSDDrive *d = FSDDriveOf(driveNumber);

    return d ? (word) (d->FDR_status | d->FDR_extStatus) : 0;
}

MediaType DriveGetDefaultMedia(word driveNumber)
{
    FSDDrive *d = FSDDriveOf(driveNumber);

    return d ? d->FDR_media : MEDIA_NONEXISTENT;
}

/* the media a floppy drive takes besides its own (the usual compatibility of the densities) */
static Boolean FloppyTakes(MediaType drive, MediaType media)
{
    switch (drive) {
    case MEDIA_1M44:
	return media == MEDIA_720K;
    case MEDIA_1M2:
	return media == MEDIA_360K || media == MEDIA_320K ||
	       media == MEDIA_180K || media == MEDIA_160K;
    case MEDIA_360K:
	return media == MEDIA_320K || media == MEDIA_180K ||
	       media == MEDIA_160K;
    default:
	return FALSE;
    }
}

Boolean DriveTestMediaSupport(word driveNumber, MediaType media)
{
    FSDDrive *d = FSDDriveOf(driveNumber);

    if (!d)
	return FALSE;
    if (d->FDR_media == media)
	return TRUE;
    return (d->FDR_status & DS_MEDIA_REMOVABLE) &&
	   FloppyTakes((MediaType) d->FDR_media, media);
}

char *DriveGetName(word driveNumber, char *buffer, word bufferSize)
{
    FSDDrive *d = FSDDriveOf(driveNumber);
    size_t n;

    if (!d)
	return NULL;
    n = strlen(d->FDR_name);
    if (n + 1 > bufferSize)
	return NULL;
    memcpy(buffer, d->FDR_name, n + 1);
    return buffer + n;		/* at the null, as driveC.asm */
}
