/*
 * netDir.c -- after netDir.asm: directory services.
 */
#include "netInt.h"
#include <Ansi/string.h>

/* NetGetVolumeName: the name of the volume number into `buffer' */
void _pascal NetGetVolumeName(char *buffer, byte volume)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_dsSi = buffer;
    r.DR_dx = volume;
    (void) NetCallDriver(DR_NET_GET_VOLUME_NAME, &r);
}

/* NetGetDriveCurrentPath: the current directory of a drive; the return code */
byte _pascal NetGetDriveCurrentPath(char *buffer, char driveLetter)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_dsSi = buffer;
    r.DR_dx = (byte) driveLetter;
    (void) NetCallDriver(DR_NET_GET_DRIVE_CURRENT_PATH, &r);
    return (byte) r.DR_ax;
}
