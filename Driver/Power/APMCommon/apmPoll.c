/*
 * apmPoll.c -- the poll of the APM BIOS and DR_POWER_GET_STATUS of the
 * APM power drivers (apmPoll.asm).
 *
 * A routine timer (twice a second, after 15 s) has the UI thread look at
 * the BIOS (one call at a time): while a "shut down?" dialog is up, for
 * its answer (apmVerify.goc); otherwise for the BIOS's events
 * (APMPollForWarnings).
 *
 * DR_POWER_GET_STATUS:
 *   PGST_POWER_ON_WARNINGS, PGST_POLL_WARNINGS  the next BIOS event
 *     (530Bh) taken in: a suspend request, a low battery and a critical
 *     resume are warnings; 1.1's user suspend request is noted; ax the
 *     current warnings, bx WARNINGS_SUPPORTED
 *   PGST_STATUS, PGST_BATTERY_CHARGE_MINUTES, _PERCENT  apm11Poll.c
 *   the backup battery: not supported
 *
 * APMPollForWarnings: a suspend request counts down 20 polls, then the
 * machine suspends; before that it suspends when no restricted device
 * is on, or asks the user (APMCheckForOnOffPress has no code on a PC:
 * every request counts as a press of the on/off button, as in the asm).
 * New warnings are shown, one dialog at a time.
 */
#include "apm.h"
#include <initfile.h>
#include <sysstats.h>
#include <uDialog.h>
#include <string.h>

/* the UI's part of the poll (APMBatteryPollStep2) */
static void APMBatteryPollStep2(word ax, word bx, word cx, word dx, word si,
				word di)
{
    (void) ax; (void) bx; (void) cx; (void) dx; (void) si; (void) di;
    uiBusyElsewhere = 0;
    if (waitingForResponse)
	APMLookForResponse();
    else
	APMPollForWarnings();
}

void APMPollBattery(word data, dword tickCount)
{
    (void) data;
    (void) tickCount;
    if (!SysGetInfo(SGIT_UI_PROCESS) || uiBusyElsewhere)
	return;				/* no UI, or the last is pending */
    uiBusyElsewhere = 1;
    CallRoutineInUI(APMBatteryPollStep2, 0, 0, 0, 0, 0);
}

/* the warnings an event changes: currentWarnings & keep | set,
 * reportedWarnings & keepReported | setReported */
typedef struct {
    word keep, set, keepReported, setReported;
} WarningUpdate;

/* APMHandleAPMEvent: TRUE if the warnings change (*u) */
static Boolean APMHandleAPMEvent(word event, WarningUpdate *u)
{
    switch (event) {
    case APME_SUSPEND_REQUEST:
	u->keep = 0xffff;
	u->set = PW_APM_BIOS_SUSPEND_REQUEST;
	u->keepReported = 0xffff;
	u->setReported = 0;
	return TRUE;
    case APME_CRITICAL_RESUME:
	u->keep = 0;
	u->set = PW_APM_BIOS_RESTORE_FROM_CRITICAL_SUSPEND;
	u->keepReported = 0;
	u->setReported = APMRecoverFromCriticalSuspend() ?
	    PW_APM_BIOS_RESTORE_FROM_CRITICAL_SUSPEND : 0;
	return TRUE;
    case APME_BATTERY_LOW:
	u->keep = 0xffff;
	u->set = PW_MAIN_BATTERY;
	u->keepReported = 0xffff;
	u->setReported = 0;
	return TRUE;
#if APM_VERSION >= 0x0101
    case APME_USER_SUSPEND_REQUEST:
	miscState |= MS_ON_OFF_PRESS;
	return FALSE;
#endif
    default:
	/* 0 (no non-standard warnings), the stand-by request, the
	 * resumes, 1.1's status change, time update, critical suspend and
	 * user stand-by request: ignored */
	return FALSE;
    }
}

static Boolean APMGetStatusWarnings(DriverRegs *r)
{
    ghal_dos_regs d;
    WarningUpdate u;
    Boolean none;

    memset(&d, 0, sizeof(d));
    APMLockBIOS();
    none = CallAPM(APMSC_GET_PM_EVENT, &d);	/* carry: no event */
    APMUnlockBIOS();
    if (!none && APMHandleAPMEvent((word) d.ebx, &u)) {
	currentWarnings = (currentWarnings & u.keep) | u.set;
	reportedWarnings = (reportedWarnings & u.keepReported) |
	    u.setReported;
    }
    r->DR_ax = currentWarnings;
    r->DR_bx = WARNINGS_SUPPORTED;
    return FALSE;
}

Boolean APMGetStatus(DriverRegs *r)
{
    switch ((word) r->DR_ax) {
    case PGST_POWER_ON_WARNINGS:
    case PGST_POLL_WARNINGS:
	return APMGetStatusWarnings(r);
    case PGST_STATUS:
	return APMGetStatusACLine(r);
    case PGST_BATTERY_CHARGE_MINUTES:
	return APMGetStatusBatteryLifeMain(r);
    case PGST_BATTERY_CHARGE_PERCENT:
	return APMGetStatusBatteryMain(r);
    default:
	return TRUE;		/* the backup battery: unknown */
    }
}

/* APMDetermineNewWarning: the first warning (from the top) that is
 * supported, active and not reported; its string index, *mask its bit */
static word APMDetermineNewWarning(word active, word supported, word *mask)
{
    word i, m = PW_MAIN_BATTERY;

    for (i = 0; i < 16; i++, m >>= 1)
	if ((supported & m) && (active & m) && !(reportedWarnings & m))
	    break;
    *mask = m;
    return i;
}

void APMPollForWarnings(void)
{
    DriverRegs r;
    word ax, index, mask, reason;

    memset(&r, 0, sizeof(r));
    r.DR_ax = PGST_POLL_WARNINGS;
    (void) PowerStrategy(DR_POWER_GET_STATUS, &r);
    ax = (word) r.DR_ax;
    if (!ax)
	return;
    if (ax & PW_APM_BIOS_SUSPEND_REQUEST) {
	if (--suspendRequestCountdown == 0) {
	    APMForceSuspend();		/* time's up */
	    return;
	}
	if (!APMCheckForOnOffPress()) {
	    /* a press of the on/off button */
	    if (!APMVerifyLongTermIdleOK(&reason))
		APMForceSuspend();
	    else
		APMVerifySuspendWithUser(reason);
	    return;
	}
    } else
	suspendRequestCountdown = SUSPEND_REQUEST_COUNTDOWN_VALUE;

    ax &= ~reportedWarnings;		/* the new ones */
    if (!ax)
	return;
    index = APMDetermineNewWarning(ax, (word) r.DR_bx, &mask);
    if (index < 16 &&
	!DisplayMessage(CDBF_SYSTEM_MODAL |
			(CDT_WARNING << CDBF_DIALOG_TYPE_OFFSET) |
			(GIT_NOTIFICATION << CDBF_INTERACTION_TYPE_OFFSET),
			index))
	reportedWarnings |= mask;
}
