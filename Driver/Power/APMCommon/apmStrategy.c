/*
 * apmStrategy.c -- the strategy, init and exit of the APM power drivers
 * (apmStrategy.asm), and their variables (apmVariables.def).
 *
 * DR_INIT: the BIOS must have APM (5300h: "PM" in bx; APM 1.0: version
 * 1.0 exactly); the driver connects to its real mode interface (5301h;
 * if it is connected already, it disconnects and connects again), tells
 * an APM 1.1 BIOS it is a 1.1 driver (530Eh), starts the poll of the
 * BIOS's events, hooks SST_DEVICE_POWER and sets the ports and the
 * display to the state it keeps (on: ready; off: off).  DR_EXIT stops
 * the poll and disconnects.  DR_POWER_SET_STATUS and
 * DR_POWER_LONG_TERM_IDLE_END are not supported.
 *
 * Differences from the asm: DR_EXIT unhooks SST_DEVICE_POWER, removes
 * the password monitor and frees the response queues (the asm left
 * them); the retry of the connect
 * stops when the BIOS keeps failing (the asm looped for ever).
 */
#include "apm.h"
#include <timer.h>
#include <system.h>
#include <string.h>

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(APMPowerStrategy), 0, DRIVER_TYPE_POWER_MANAGEMENT
};

/* apmVariables.def */
byte serialPowerStatus[NUM_SERIAL_PORTS] = {
    SR_RESTRICTED, SR_RESTRICTED, SR_RESTRICTED, SR_RESTRICTED
};
byte parallelPowerStatus[NUM_PARALLEL_PORTS] = {
    SR_RESTRICTED, SR_RESTRICTED, SR_RESTRICTED, SR_RESTRICTED
};
byte displayPowerStatus[NUM_DISPLAY_CONTROLS] = { SR_DEVICE_ON };
word suspendRequestCountdown = MAX_SUSPEND_REQUEST_LIMIT;
byte powerDownOnIdle = AOIS_STAND_BY;	/* DEFAULT_ACTION_ON_IDLE */
word currentWarnings, reportedWarnings;
word supportFlags;
QueueHandle responseQueue;
byte waitingForResponse;
byte verifyDialog;
byte suspendRecover;
word uiBusyElsewhere;
byte miscState;
word protoMajorMinor;

static TimerHandle pollingTimerHandle;
static word pollingTimerID;

Boolean PowerStrategy(word function, DriverRegs *r)
{
    return APMPowerStrategy(function, r);
}

Boolean CallAPM(byte subcommand, ghal_dos_regs *r)
{
    r->eax = (APM_MAJOR_COMMAND << 8) | subcommand;
    r->flags = 0;
    if (ghal_dos_int(APM_COMMAND_IRQ, r) != GHAL_OK) {
	r->eax = 0x8600;		/* APMEC_APM_NOT_PRESENT */
	return TRUE;
    }
    return (r->flags & 1) != 0;
}

/* PowerDeviceNotification of powerCode.c hooks SST_DEVICE_POWER: the
 * driver calls PowerInit only for that (the poll is its own) */
static const PowerCommonConfig noPoll = {
    NULL, 0, 0, NUMBER_OF_CUSTOM_POWER_WARNINGS
};

static Boolean APMInit(void)
{
    ghal_dos_regs r;
    int tries;
    Boolean c;

    memset(&r, 0, sizeof(r));
    r.ebx = APMDID_SYSTEM_BIOS;
    APMLockBIOS();
    c = CallAPM(APMSC_CHECK_EXISTANCE, &r);
    APMUnlockBIOS();
    if (c)
	return TRUE;			/* no APM */
#if APM_VERSION == 0x0100
    if ((word) r.eax != APM_VERSION_BCD)
	return TRUE;			/* the wrong version */
#endif
    protoMajorMinor = (word) r.eax;
    if ((word) r.ebx != (('P' << 8) | 'M'))
	return TRUE;
    supportFlags = (word) r.ecx;

    APMLockBIOS();
    for (tries = 0; tries < 2; tries++) {
	memset(&r, 0, sizeof(r));
	r.ebx = APMDID_SYSTEM_BIOS;
	if (!CallAPM(APMSC_ESTABLISH_CONNECTION, &r))
	    break;
	/* APMEC_CONNECTION_ALREADY_ESTABLISHED: again from the start */
	memset(&r, 0, sizeof(r));
	r.ebx = APMDID_SYSTEM_BIOS;
	(void) CallAPM(APMSC_DISCONNECT, &r);
    }
    APMUnlockBIOS();
    if (tries == 2)
	return TRUE;

#if APM_VERSION >= 0x0101
    memset(&r, 0, sizeof(r));
    r.ebx = APMDID_SYSTEM_BIOS;
    r.ecx = APM_VERSION_BCD;
    APMLockBIOS();
    (void) CallAPM(APMSC_DRIVER_VERSION, &r);	/* EC: ax == cx */
    APMUnlockBIOS();
#endif

    if (!responseQueue)
	responseQueue = GeodeAllocQueue();
    if (!pollingTimerHandle)
	pollingTimerHandle = TimerStart(TIMER_ROUTINE_CONTINUAL,
					TimerRoutineOptr(APMPollBattery),
					BATTERY_POLL_INITIAL_WAIT, 0,
					BATTERY_POLL_INTERVAL,
					&pollingTimerID);
    PowerInit(&noPoll);
    APMEnforceWorldView();
    return FALSE;
}

static void APMExit(void)
{
    ghal_dos_regs r;

    if (pollingTimerHandle) {
	(void) TimerStop(pollingTimerHandle, pollingTimerID);
	pollingTimerHandle = 0;
    }
    PowerExit();
    memset(&r, 0, sizeof(r));
    r.ebx = APMDID_SYSTEM_BIOS;
    APMLockBIOS();
    (void) CallAPM(APMSC_DISCONNECT, &r);
    APMUnlockBIOS();
    APMRemovePasswordMonitor();
    if (responseQueue) {
	GeodeFreeQueue(responseQueue);
	responseQueue = 0;
    }
    PowerFreeMessageQueue();
}

Boolean APMPowerStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
	return APMInit();
    case DR_EXIT:
	APMExit();
	return FALSE;
    case DR_SUSPEND:
	return FALSE;
    case DR_UNSUSPEND:
	APMEnforceWorldView();
	return FALSE;
    case DR_POWER_IDLE:
	APMIdle();
	return FALSE;
    case DR_POWER_NOT_IDLE:
    case DR_POWER_NOT_IDLE_ON_INTERRUPT_COMPLETION:
	APMNotIdle();
	return FALSE;
    case DR_POWER_LONG_TERM_IDLE:
	return APMLongTermIdle();
    case DR_POWER_GET_STATUS:
	return APMGetStatus(r);
    case DR_POWER_DEVICE_ON_OFF:
	return APMDeviceOnOff(r);
    case DR_POWER_ON_OFF_NOTIFY:
	return APMRegisterPowerOnOffNotify(
	    (PowerNotifyRoutine *) r->DR_farPtr);
    case DR_POWER_ON_OFF_UNREGISTER:
	return APMOnOffUnregister((PowerNotifyRoutine *) r->DR_farPtr);
    case DR_POWER_PASSWORD_OK_OLD:
	APMPasswordOK();
	return FALSE;
    case DR_POWER_RTC_ACK_OLD:
	return FALSE;			/* no RTC interrupt on a PC */
    case DR_POWER_ESC_COMMAND:
	return APMEscCommand(r);
    default:
	/* DR_POWER_SET_STATUS, the old password calls (USE_DEFAULT_
	 * PASSWORD_CODE: not supported), DR_POWER_LONG_TERM_IDLE_END */
	return TRUE;
    }
}
