/*
 * apmEsc.c -- DR_POWER_ESC_COMMAND of the APM power drivers (apmEsc.asm),
 * si the PowerEscCommand:
 *   POWER_ESC_PASSWORD_VERIFY, _SET, _DISABLE  nothing (no BIOS password)
 *   POWER_ESC_PASSWORD_OK     the password monitor removed
 *   POWER_ESC_RTC_ACK         nothing (no RTC interrupt on a PC)
 *   POWER_ON_OFF_PRESS        nothing (no complex on/off button)
 *   POWER_ESC_PASSWORD_MONITOR  cx non-zero: install it, zero: remove it
 *   POWER_ESC_GET_VERSION     ax the BIOS's APM version (BCD)
 *   POWER_ESC_SUSPEND         suspend at the next idle
 * The supported ones return carry clear (as in the asm, whatever the
 * routine returned), the others carry set.
 *
 * Difference from the asm: a command one past its table was taken (ja);
 * not here.
 */
#include "apm.h"
#include <initfile.h>

/* PowerEscCommand (powerDr.def: etype word, 0, 2) */
enum {
    POWER_ESC_PASSWORD_VERIFY = 0,
    POWER_ESC_PASSWORD_SET = 2,
    POWER_ESC_PASSWORD_DISABLE = 4,
    POWER_ESC_PASSWORD_OK = 6,
    POWER_ESC_RTC_ACK = 8,
    POWER_ON_OFF_PRESS = 10,
    POWER_ESC_PASSWORD_MONITOR = 12,
    POWER_ESC_GET_VERSION = 22,
    POWER_ESC_SUSPEND = 24
};

void APMForceSuspend(void)
{
    powerDownOnIdle |= AOIS_SUSPEND;
    APMSendSuspendResumeGCN(APM_ISRT_SUSPEND);
    InitFileCommit();
}

Boolean APMEscCommand(DriverRegs *r)
{
    switch ((word) r->DR_si) {
    case POWER_ESC_PASSWORD_VERIFY:
    case POWER_ESC_PASSWORD_SET:
    case POWER_ESC_PASSWORD_DISABLE:
    case POWER_ESC_RTC_ACK:
    case POWER_ON_OFF_PRESS:
	return FALSE;
    case POWER_ESC_PASSWORD_OK:
	APMPasswordOK();
	return FALSE;
    case POWER_ESC_PASSWORD_MONITOR:
	if (r->DR_cx)
	    APMInstallPasswordMonitor();
	else
	    APMRemovePasswordMonitor();
	return FALSE;
    case POWER_ESC_GET_VERSION:
	r->DR_ax = protoMajorMinor;
	return FALSE;
    case POWER_ESC_SUSPEND:
	APMForceSuspend();
	return FALSE;
    default:
	return TRUE;
    }
}
