/*
 * nopower.c -- the empty power management driver (nopower.asm): the
 * template of the DOS16 power drivers, for a machine without power
 * management.  It polls for warnings (none come), asks for the password
 * at the long term idle, and with "[power] showDevices" (default true)
 * tells the user the first time a serial or parallel port is opened.
 * Every host: it touches no hardware.
 *
 * Functions (Internal/powerDr.h):
 *   DR_INIT       "[power] showDevices"; PowerInit (the poll after 30 s,
 *                 then every 4 s; SST_DEVICE_POWER)
 *   DR_EXIT       PowerExit; DR_SUSPEND is DR_EXIT, DR_UNSUSPEND DR_INIT
 *   the idle calls  nothing
 *   DR_POWER_LONG_TERM_IDLE  MSG_USER_PROMPT_FOR_PASSWORD to the UI;
 *                 carry set: the driver has dealt with it
 *   DR_POWER_GET_STATUS  no warnings (bx: all supported), no PowerStatus
 *   DR_POWER_DEVICE_ON_OFF  the note for a port that goes on the first
 *                 time
 *   the rest      carry: not supported
 *
 * Differences from the asm:
 *   - the asm's function table had an entry less than the protocol (it
 *     lacked DR_POWER_PASSWORD_OK_OLD, so the entries after it were off
 *     by one); every one of them returned carry, and so do they here.
 *   - the non-EC asm cleared SERIAL_PASSIVE before it tested it, so the
 *     passive ports used the active table and strings (EC: a fatal
 *     error); here the passive ones are told as passive.
 *   - LPT4 has no string (the asm used the next chunk); no note.
 */
#include "nopower.h"
#include <initfile.h>
#include <sysstats.h>
#include <uDialog.h>
#include <string.h>

static Boolean NoPowerStrategy(word function, DriverRegs *r);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(NoPowerStrategy), 0, DRIVER_TYPE_POWER_MANAGEMENT
};

#define SERIAL_PASSIVE	0x8000

static const PowerCommonConfig config = {
    BatteryPoll,
    30 * 60,			/* BATTERY_POLL_INITIAL_WAIT */
    4 * 60,			/* BATTERY_POLL_INTERVAL */
    NUMBER_OF_CUSTOM_POWER_WARNINGS
};

static Boolean notifyAboutDevices = TRUE;
static word comPortsOpen[4], comPPortsOpen[4], lptPortsOpen[4];

Boolean PowerStrategy(word function, DriverRegs *r)
{
    return NoPowerStrategy(function, r);
}

static void NoPowerInit(void)
{
    Boolean b;

    if (!InitFileReadBoolean("power", "showDevices", &b) && !b)
	notifyAboutDevices = FALSE;
    PowerInit(&config);
}

static Boolean NoPowerGetStatus(DriverRegs *r)
{
    switch ((word) r->DR_ax) {
    case PGST_POWER_ON_WARNINGS:
    case PGST_POLL_WARNINGS:
	r->DR_ax = 0;		/* no warnings */
	r->DR_bx = 0xffff;	/* mask PowerWarnings or PW_..._CUSTOM */
	return FALSE;
    case PGST_STATUS:
	r->DR_ax = r->DR_bx = 0;	/* no PowerStatus supported */
	return FALSE;
    default:
	return TRUE;
    }
}

static void NoPowerDeviceOnOff(DriverRegs *r)
{
    word unit = (word) r->DR_bx, *open, index;

    PowerDeviceOnOff(r);
    if (!notifyAboutDevices)
	return;
    switch ((word) r->DR_ax) {
    case PDT_PARALLEL_PORT:
	if (unit >= 4)
	    return;
	open = &lptPortsOpen[unit];
	index = unit < NPS_NUM_LPT ? NPS_OPEN_LPT1 + unit : 0xffff;
	break;
    case PDT_SERIAL_PORT:
	if (unit & SERIAL_PASSIVE) {
	    unit &= 0x3fff;	/* the passive bit duplicated in bit 14 */
	    if (unit >= 4)
		return;
	    open = &comPPortsOpen[unit];
	    index = NPS_OPEN_PCOM1 + unit;
	} else {
	    if (unit >= 4)
		return;
	    open = &comPortsOpen[unit];
	    index = NPS_OPEN_COM1 + unit;
	}
	break;
    default:
	return;
    }
    /* only the first time a port goes on */
    {
	word was = *open;

	*open = (word) r->DR_cx;
	if (!r->DR_cx || was || index == 0xffff)
	    return;
    }
    CallRoutineInUI(DisplayMessageRoutine,
		    CDBF_SYSTEM_MODAL |
		    (CDT_NOTIFICATION << CDBF_DIALOG_TYPE_OFFSET) |
		    (GIT_NOTIFICATION << CDBF_INTERACTION_TYPE_OFFSET),
		    0, 0, 0, index);
}

static Boolean NoPowerStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
    case DR_UNSUSPEND:
	NoPowerInit();
	return FALSE;
    case DR_EXIT:
    case DR_SUSPEND:
	PowerExit();
	if (function == DR_EXIT)
	    PowerFreeMessageQueue();
	return FALSE;
    case DR_POWER_IDLE:
    case DR_POWER_NOT_IDLE:
    case DR_POWER_NOT_IDLE_ON_INTERRUPT_COMPLETION:
	return FALSE;
    case DR_POWER_LONG_TERM_IDLE:
	PowerPromptForPassword();
	return TRUE;
    case DR_POWER_GET_STATUS:
	return NoPowerGetStatus(r);
    case DR_POWER_DEVICE_ON_OFF:
	NoPowerDeviceOnOff(r);
	return FALSE;
    default:
	/* DR_POWER_SET_STATUS, the passwords, the notify routines,
	 * DR_POWER_ESC_COMMAND (WARNING NO_POWER_DRIVER_UNSUPPORTED_
	 * FUNCTION in the EC asm), DR_POWER_LONG_TERM_IDLE_END */
	return TRUE;
    }
}
