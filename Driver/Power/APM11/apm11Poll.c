/*
 * apm11Poll.c -- the power status of the APM power drivers
 * (apm11Poll.asm; apm10Poll.asm is the same file): 530Ah, the power
 * status of all BIOS devices.
 *
 *   PGST_STATUS  PS_AC_ADAPTER_CONNECTED (bh, the AC line status) and
 *                PS_CHARGING (bl, the battery status); bx the ones the
 *                BIOS knows
 *   PGST_BATTERY_CHARGE_PERCENT  cl (0-100) * 10 in dx:ax
 *   PGST_BATTERY_CHARGE_MINUTES  dx, the battery time, in minutes
 *
 * Difference from the asm: a time in seconds was divided by 60 with the
 * seconds still in dx and the remainder left there (dx:ax was not the
 * minutes); here dx:ax is the minutes.
 */
#include "apm.h"
#include <string.h>

static Boolean GetPowerStatus(ghal_dos_regs *d)
{
    Boolean c;

    memset(d, 0, sizeof(*d));
    d->ebx = APMDID_ALL_BIOS_DEVICES;
    APMLockBIOS();
    c = CallAPM(APMSC_GET_POWER_STATUS, d);
    APMUnlockBIOS();
    return c;
}

Boolean APMGetStatusACLine(DriverRegs *r)
{
    ghal_dos_regs d;
    word ax = 0, supported = 0;
    byte ac, battery;

    if (GetPowerStatus(&d)) {
	r->DR_ax = r->DR_bx = 0;
	return TRUE;
    }
    ac = (byte) (d.ebx >> 8);
    battery = (byte) d.ebx;
    if (ac != ACLS_UNKNOWN) {
	supported |= PS_AC_ADAPTER_CONNECTED;
	if (ac == ACLS_ON_LINE)
	    ax |= PS_AC_ADAPTER_CONNECTED;
    }
    if (battery != BS_UNKNOWN) {
	supported |= PS_CHARGING;
	if (battery == BS_CHARGING)
	    ax |= PS_CHARGING;
    }
    r->DR_ax = ax;
    r->DR_bx = supported;
    return FALSE;
}

Boolean APMGetStatusBatteryMain(DriverRegs *r)
{
    ghal_dos_regs d;
    byte percent;

    if (GetPowerStatus(&d))
	return TRUE;
    percent = (byte) d.ecx;
    if (percent == 0xff)
	return TRUE;			/* unknown */
    r->DR_ax = (word) (percent * 10);
    r->DR_dx = 0;
    return FALSE;
}

Boolean APMGetStatusBatteryLifeMain(DriverRegs *r)
{
    ghal_dos_regs d;
    word t;

    if (GetPowerStatus(&d))
	return TRUE;
    t = (word) d.edx;
    if (t == BT_TIME_UNKNOWN)
	return TRUE;
    if (t & BT_TIME_IN_MINUTES)
	t &= BT_TIME;
    else
	t /= 60;			/* seconds */
    r->DR_ax = t;
    r->DR_dx = 0;
    return FALSE;
}
