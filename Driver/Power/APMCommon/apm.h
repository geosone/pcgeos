/*
 * apm.h -- what the APM power drivers share (APMCommon/, beside the asm:
 * apmConstant.def, apmVariables.def and the configuration of
 * apm11Configure.def, apm10Configure.def).  The drivers are built from
 * these files with APM_MINOR_VERSION 1 (APM11/, apm11.geo) or 0 (APM10/,
 * apmpwr.geo), as apmpwrManager.asm set it; the rest of their
 * configuration is the same (a PC: 4 serial ports, 4 parallel ports, one
 * display, an AC adapter, a known main battery life, BIOS events polled
 * twice a second after 15 s, the stand-by on idle).
 *
 * The BIOS is called through int 15h, function 53xxh, in real mode
 * (ghal_dos_int), as the asm did, serialized with ghal_hostlock (the
 * asm's SysLockBIOS); the protected mode interfaces of APM (5302h,
 * 5303h) are not used.  Port32/ABI.md 7.7.
 */
#ifndef APM_H
#define APM_H

#include "powerCommon.h"
#include <ghal.h>

#ifndef APM_MINOR_VERSION
#define APM_MINOR_VERSION	1
#endif
#define APM_MAJOR_VERSION	1
#define APM_VERSION		((APM_MAJOR_VERSION << 8) | APM_MINOR_VERSION)
/* the BCD version the BIOS is asked for (and, for 1.0, must report) */
#define APM_VERSION_BCD		APM_VERSION

/* the configuration (apm11Configure.def; apm10Configure.def the same) */
#define NUM_SERIAL_PORTS	4
#define NUM_PARALLEL_PORTS	4
#define NUM_DISPLAY_CONTROLS	1
#define NUM_OF_DEVICES		(NUM_SERIAL_PORTS + NUM_PARALLEL_PORTS + \
				 NUM_DISPLAY_CONTROLS)
#define MAX_SUSPEND_REQUEST_LIMIT	20
#define SUSPEND_REQUEST_COUNTDOWN_VALUE	20
#define APM_MAX_CALL_BACKS	10
#define BATTERY_POLL_INITIAL_WAIT	(15 * 60)
#define BATTERY_POLL_INTERVAL		30

#define NUMBER_OF_CUSTOM_POWER_WARNINGS	3
#define PW_APM_BIOS_STAND_BY_REQUEST	PW_CUSTOM_1
#define PW_APM_BIOS_SUSPEND_REQUEST	(PW_CUSTOM_1 >> 1)	/* custom 2 */
#define PW_APM_BIOS_RESTORE_FROM_CRITICAL_SUSPEND (PW_CUSTOM_1 >> 2)
#define WARNINGS_SUPPORTED	(PW_MAIN_BATTERY | \
				 PW_APM_BIOS_STAND_BY_REQUEST | \
				 PW_APM_BIOS_SUSPEND_REQUEST | \
				 PW_APM_BIOS_RESTORE_FROM_CRITICAL_SUSPEND)

/* apmConstant.def */
#define APM_COMMAND_IRQ		0x15
#define APM_MAJOR_COMMAND	0x53
enum {
    APMSC_CHECK_EXISTANCE = 0x00,
    APMSC_ESTABLISH_CONNECTION = 0x01,
    APMSC_DISCONNECT = 0x04,
    APMSC_CPU_IDLE = 0x05,
    APMSC_CPU_BUSY = 0x06,
    APMSC_SET_DEVICE_STATE = 0x07,	/* = APMSC_ENTER_SUSPEND_STATE */
    APMSC_GET_POWER_STATUS = 0x0a,
    APMSC_GET_PM_EVENT = 0x0b,
    APMSC_DRIVER_VERSION = 0x0e
};

/* APMSupportFlag */
#define APMSF_BIOS_POWER_MANAGER_DISABLED	0x0008
#define APMSF_CPU_IDLE_SLOWS_PROCESSOR		0x0004
#define APMSF_32_BIT_PROTECTED_MODE_ALLOWED	0x0002
#define APMSF_16_BIT_PROTECTED_MODE_ALLOWED	0x0001

/* APMState */
enum {
    APMS_READY, APMS_STAND_BY, APMS_SUSPEND, APMS_OFF,
    APMS_REQUEST_PROCESSING, APMS_REQUEST_REJECTED	/* 1.1 */
};

/* ACLineStatus, BatteryStatus */
#define ACLS_OFF_LINE	0x00
#define ACLS_ON_LINE	0x01
#define ACLS_UNKNOWN	0xff
#define BS_CHARGING	0x03
#define BS_UNKNOWN	0xff

/* BatteryTime */
#define BT_TIME_IN_MINUTES	0x8000
#define BT_TIME			0x7fff
#define BT_TIME_UNKNOWN		0xffff

/* APMEvent */
enum {
    APME_STAND_BY_REQUEST = 1,
    APME_SUSPEND_REQUEST,
    APME_NORMAL_RESUME,
    APME_CRITICAL_RESUME,
    APME_BATTERY_LOW,
    APME_POWER_STATUS_CHANGE,		/* 1.1 */
    APME_UPDATE_TIME,
    APME_CRITICAL_SUSPEND,
    APME_USER_STANDBY_REQUEST,
    APME_USER_SUSPEND_REQUEST,
    APME_STANDBY_RESUME
};

/* APMErrorCode */
#define APMEC_CONNECTION_ALREADY_ESTABLISHED	0x02

/* APMDeviceID */
#define APMDID_SYSTEM_BIOS		0x0000
#define APMDID_ALL_BIOS_DEVICES		0x0001
#define APMDID_DISPLAY			0x0100
#define APMDID_PARALLEL_PORT_LPT1	0x0300
#define APMDID_SERIAL_PORT_COM1		0x0400

/* SuspendRestriction (a 2-bit record) */
#define SR_RESTRICTED	0x02	/* no power-off while the device is on */
#define SR_DEVICE_ON	0x01

/* ActionOnIdleState */
#define AOIS_SUSPEND	0x80	/* suspend at the next idle */
#define AOIS_STAND_BY	0x40	/* stand-by at idle */
#define AOIS_ON_STAND_BY 0x20	/* in stand-by now */

/* InstantSuspendResumeType (gcnlist.goh, which plain C files lack) */
#define APM_ISRT_SUSPEND		0
#define APM_ISRT_RESUME			1
#define APM_ISRT_SUSPEND_REFUSED	2

/* MiscState (REQUIRES_MISC_STATE) */
#define MS_ON_OFF_PRESS	0x80

/* the strings of StringsUI (apmStrings.goc) by index (PowerString):
 * the 16 warnings, then these */
enum {
    APMS_STR_POWER_OFF_CUSTOM = 16,
    APMS_STR_SERIAL_ON,
    APMS_STR_PARALLEL_ON,
    APMS_STR_PCMCIA_ON,
    APMS_STR_DISPLAY_ON,
    APMS_STR_SPEAKER_ON,
    APMS_STR_COUNT
};

/* apmVariables.def (apmStrategy.c) */
extern byte serialPowerStatus[NUM_SERIAL_PORTS];
extern byte parallelPowerStatus[NUM_PARALLEL_PORTS];
extern byte displayPowerStatus[NUM_DISPLAY_CONTROLS];
extern word suspendRequestCountdown;
extern byte powerDownOnIdle;
extern word currentWarnings, reportedWarnings;
extern word supportFlags;
extern QueueHandle responseQueue;
extern byte waitingForResponse;
extern byte verifyDialog;
extern byte suspendRecover;
extern word uiBusyElsewhere;
extern byte miscState;
extern word protoMajorMinor;

/* CallAPM: int 15h, ah 53h, al the subcommand; TRUE: carry (ah the
 * APMErrorCode).  r has the other registers in and out. */
extern Boolean CallAPM(byte subcommand, ghal_dos_regs *r);
/* the BIOS lock (SysLockBIOS / APMLockBIOSNB, APMUnlockBIOS) */
#define APMLockBIOS()	ghal_hostlock_enter()
#define APMUnlockBIOS()	ghal_hostlock_leave()

/* apmStrategy.c */
extern Boolean APMPowerStrategy(word function, DriverRegs *r);

/* apmIdle.goc */
extern void    APMIdle(void);
extern void    APMNotIdle(void);
extern Boolean APMLongTermIdle(void);
extern void    APMSendSuspendResumeGCN(word type);
extern void    APMRecoverFromSuspend(PowerNotifyChange change);
extern Boolean APMVerifyLongTermIdleOK(word *reason);
extern Boolean APMRecoverFromCriticalSuspend(void);

/* apmOnOff.c */
extern Boolean APMDeviceOnOff(DriverRegs *r);

/* apmUtil.c */
extern void    APMEnforceWorldView(void);

/* apmRegister.c */
extern Boolean APMRegisterPowerOnOffNotify(PowerNotifyRoutine *fn);
extern Boolean APMOnOffUnregister(PowerNotifyRoutine *fn);
extern void    APMCallPowerNotifyCallbacks(PowerNotifyChange change);

/* apmPoll.c */
extern void    APMPollBattery(word data, dword tickCount);
extern Boolean APMGetStatus(DriverRegs *r);
extern void    APMPollForWarnings(void);

/* apm11Poll.c (apm10Poll.c) */
extern Boolean APMGetStatusACLine(DriverRegs *r);
extern Boolean APMGetStatusBatteryMain(DriverRegs *r);
extern Boolean APMGetStatusBatteryLifeMain(DriverRegs *r);

/* apmEsc.c */
extern Boolean APMEscCommand(DriverRegs *r);
extern void    APMForceSuspend(void);

/* apmPassword.c */
extern void    APMInstallPasswordMonitor(void);
extern void    APMRemovePasswordMonitor(void);
extern void    APMPasswordOK(void);

/* apmVerify.goc */
extern void    APMVerifySuspendWithUser(word reason);
extern void    APMLookForResponse(void);
extern optr    APMGetUIAppObject(void);
extern void    APMHoldUpInput(Boolean hold);
extern void    APMRestartScreenSaver(void);

/* apmCustom.c */
extern Boolean APMCheckForOnOffPress(void);
extern void    APMReadRTC(void);

#endif /* APM_H */
