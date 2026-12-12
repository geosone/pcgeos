/*
 * apmOnOff.c -- DR_POWER_DEVICE_ON_OFF of the APM power drivers
 * (apmOnOff.asm): the state of the serial and parallel ports and the
 * display is kept (SR_DEVICE_ON) and given to the BIOS (5307h with the
 * device's APM ID: on is ready, off is off).  PCMCIA, keyboard and
 * speaker: carry clear, nothing to do on a PC; the other devices:
 * PDE_NO_SUCH_DEVICE.
 *
 * Differences from the asm: the unit is checked (the asm indexed its
 * tables with it, and a passive serial port's unit has the passive bit,
 * 8000h, set: the passive bits are taken off); a unit past the table is
 * PDE_NO_SUCH_DEVICE.
 */
#include "apm.h"
#include <string.h>

static Boolean SetDevice(byte *status, word count, word unit, word id,
			 word state, DriverRegs *r)
{
    ghal_dos_regs d;

    if (unit >= count) {
	r->DR_ax = PDE_NO_SUCH_DEVICE;
	return TRUE;
    }
    if (state == APMS_READY)
	status[unit] |= SR_DEVICE_ON;
    else
	status[unit] &= ~SR_DEVICE_ON;
    memset(&d, 0, sizeof(d));
    d.ebx = id + unit;
    d.ecx = state;
    APMLockBIOS();
    (void) CallAPM(APMSC_SET_DEVICE_STATE, &d);	/* EC: no error */
    APMUnlockBIOS();
    return FALSE;
}

Boolean APMDeviceOnOff(DriverRegs *r)
{
    word unit = (word) r->DR_bx;
    word state = r->DR_cx ? APMS_READY : APMS_OFF;

    PowerDeviceOnOff(r);
    switch ((word) r->DR_ax) {
    case PDT_SERIAL_PORT:
	return SetDevice(serialPowerStatus, NUM_SERIAL_PORTS,
			 unit & 0x3fff, APMDID_SERIAL_PORT_COM1, state, r);
    case PDT_PARALLEL_PORT:
	return SetDevice(parallelPowerStatus, NUM_PARALLEL_PORTS, unit,
			 APMDID_PARALLEL_PORT_LPT1, state, r);
    case PDT_DISPLAY:
	return SetDevice(displayPowerStatus, NUM_DISPLAY_CONTROLS, unit,
			 APMDID_DISPLAY, state, r);
    case PDT_PCMCIA_SOCKET:
    case PDT_KEYBOARD:
    case PDT_SPEAKER:
	return FALSE;
    default:
	r->DR_ax = PDE_NO_SUCH_DEVICE;
	return TRUE;
    }
}
