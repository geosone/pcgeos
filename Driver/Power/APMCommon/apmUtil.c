/*
 * apmUtil.c -- utilities of the APM power drivers (apmUtil.asm): the
 * state the driver keeps for each device, given to the BIOS again
 * (APMEnforceWorldView: at DR_INIT, DR_UNSUSPEND and after a suspend).
 *
 * The BIOS lock: the asm grabbed the kernel's biosLock without blocking
 * (APMLockBIOSNB, from the idle) and let it go (APMUnlockBIOS); in C it
 * is ghal_hostlock (apm.h), which does not block on dos32.  The
 * GPC1-only parts (HAS_DOS_LEVEL_APM) and the default AC and battery
 * code (USE_DEFAULT_*_CODE, unused by APM10/APM11) are not ported.
 */
#include "apm.h"
#include <string.h>

/* APMSetDeviceCategoryPower: ready for a device that is on, off for the
 * others */
static void APMSetDeviceCategoryPower(const byte *status, word id,
				      word count)
{
    ghal_dos_regs r;
    word i;

    for (i = 0; i < count; i++) {
	memset(&r, 0, sizeof(r));
	r.ebx = id + i;
	r.ecx = (status[i] & SR_DEVICE_ON) ? APMS_READY : APMS_OFF;
	APMLockBIOS();
	(void) CallAPM(APMSC_SET_DEVICE_STATE, &r);	/* EC: no error */
	APMUnlockBIOS();
    }
}

void APMEnforceWorldView(void)
{
    APMSetDeviceCategoryPower(parallelPowerStatus, APMDID_PARALLEL_PORT_LPT1,
			      NUM_PARALLEL_PORTS);
    APMSetDeviceCategoryPower(serialPowerStatus, APMDID_SERIAL_PORT_COM1,
			      NUM_SERIAL_PORTS);
    APMSetDeviceCategoryPower(displayPowerStatus, APMDID_DISPLAY,
			      NUM_DISPLAY_CONTROLS);
}
