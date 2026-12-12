/*
 * powerCode.c -- the common init, exit and device code of the power
 * drivers (powerCode.asm): the battery poll timer, the SST_DEVICE_POWER
 * notification, the PCMCIA part of DR_POWER_DEVICE_ON_OFF.  powerCommon.h
 * says what is configured and what is not ported.
 */
#include "powerCommon.h"
#include <timer.h>
#include <system.h>
#include <string.h>

static TimerHandle timerHandle;
static word timerID;

/* NUMBER_OF_CUSTOM_POWER_WARNINGS of the driver (powerBattery.c) */
word powerNumCustomWarnings;

/* PowerDeviceNotification: SysSendNotification(SST_DEVICE_POWER) is
 * DR_POWER_DEVICE_ON_OFF with the four words */
static void PowerDeviceNotification(SysSubsystemType subsys,
				    SysNotificationType notif, dword ax,
				    dword bx, dword cx, dword dx)
{
    DriverRegs r;

    (void) subsys;
    (void) notif;
    memset(&r, 0, sizeof(r));
    r.DR_ax = ax;
    r.DR_bx = bx;
    r.DR_cx = cx;
    r.DR_dx = dx;
    (void) PowerStrategy(DR_POWER_DEVICE_ON_OFF, &r);
}

/* PowerInit: start the battery poll (a routine timer, continual), hook
 * the device notification */
void PowerInit(const PowerCommonConfig *config)
{
    powerNumCustomWarnings = config->PCC_numCustomWarnings;
    if (config->PCC_pollRoutine && !timerHandle)
	timerHandle = TimerStart(TIMER_ROUTINE_CONTINUAL,
				 TimerRoutineOptr(config->PCC_pollRoutine),
				 config->PCC_pollInitialWait, 0,
				 config->PCC_pollInterval, &timerID);
    (void) SysHookNotification(SST_DEVICE_POWER, PowerDeviceNotification);
}

/* PowerExit: stop the poll; unhook the notification (the asm left it
 * hooked, to a driver that was gone after DR_EXIT) */
void PowerExit(void)
{
    if (timerHandle) {
	(void) TimerStop(timerHandle, timerID);
	timerHandle = 0;
    }
    SysUnhookNotification(SST_DEVICE_POWER, PowerDeviceNotification);
}

/* PowerDeviceOnOff: the common part of DR_POWER_DEVICE_ON_OFF; only a
 * PCMCIA socket went to the PCMCIA library (not in the port) */
void PowerDeviceOnOff(DriverRegs *r)
{
    (void) r;
}
