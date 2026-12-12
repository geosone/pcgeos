/*
 * hltpwr.c -- the HLT power management driver (hltpwr.asm), dos32: when
 * GEOS is idle the CPU halts until the next interrupt, which saves power
 * and, under an emulator or a host OS, the host's CPU.  Otherwise it is
 * NoPower without the poll, the messages and PCMCIA.
 *
 * DR_POWER_IDLE did "sti; int 28h; hlt": the DOS idle hint for TSRs,
 * then the halt.  HLT is privileged in protected mode under DPMI (ring
 * 3), so the driver keeps those four instructions, and a RETF, in
 * conventional memory and calls them in real mode (ghal_dos_call, DPMI
 * 0301h), where the DPMI host lets them run; an interrupt there ends the
 * halt and is reflected to GEOS's handler as usual.  The kernel calls
 * DR_POWER_IDLE from its idle loop with interrupts on (ghal_idle's hook,
 * Port32/ABI.md 7.7).
 *
 * Functions (Internal/powerDr.h):
 *   DR_INIT       the code in conventional memory; PowerInit (only the
 *                 SST_DEVICE_POWER hook)
 *   DR_EXIT       PowerExit, the code freed; DR_SUSPEND is PowerExit,
 *                 DR_UNSUSPEND DR_INIT
 *   DR_POWER_IDLE the halt
 *   DR_POWER_NOT_IDLE, ..._ON_INTERRUPT_COMPLETION  nothing
 *   DR_POWER_LONG_TERM_IDLE  carry clear: the screen saver goes on
 *   DR_POWER_GET_STATUS  no warnings (bx: all), no PowerStatus
 *   DR_POWER_DEVICE_ON_OFF  carry clear
 *   the rest      carry: not supported
 *
 * The asm read "[power] showDevices" into a flag nothing used; not here.
 */
#include "powerCommon.h"
#include <ghal.h>
#include <string.h>

static Boolean HLTPowerStrategy(word function, DriverRegs *r);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(HLTPowerStrategy), 0, DRIVER_TYPE_POWER_MANAGEMENT
};

static const PowerCommonConfig config = {
    NULL, 0, 0, 0		/* no POLL_BATTERY, no custom warnings */
};

/* sti; int 28h; hlt; retf */
static const unsigned char idleCode[] = { 0xfb, 0xcd, 0x28, 0xf4, 0xcb };
static ghal_dos_mem idleMem;
static Boolean haveIdleMem;

Boolean PowerStrategy(word function, DriverRegs *r)
{
    return HLTPowerStrategy(function, r);
}

static void HLTPowerInit(void)
{
    if (!haveIdleMem &&
	ghal_dos_mem_alloc(sizeof(idleCode), 0, &idleMem) == GHAL_OK) {
	memcpy(idleMem.ptr, idleCode, sizeof(idleCode));
	haveIdleMem = TRUE;
    }
    PowerInit(&config);
}

static void HLTPowerIdle(void)
{
    ghal_dos_regs r;

    if (!haveIdleMem)
	return;
    memset(&r, 0, sizeof(r));
    r.cs = idleMem.segment;
    r.ip = 0;
    (void) ghal_dos_call(&r);
}

static Boolean HLTPowerStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
    case DR_UNSUSPEND:
	HLTPowerInit();
	return FALSE;
    case DR_EXIT:
	PowerExit();
	if (haveIdleMem) {
	    haveIdleMem = FALSE;
	    ghal_dos_mem_free(&idleMem);
	}
	return FALSE;
    case DR_SUSPEND:
	PowerExit();
	return FALSE;
    case DR_POWER_IDLE:
	HLTPowerIdle();
	return FALSE;
    case DR_POWER_NOT_IDLE:
    case DR_POWER_NOT_IDLE_ON_INTERRUPT_COMPLETION:
    case DR_POWER_LONG_TERM_IDLE:
	return FALSE;
    case DR_POWER_GET_STATUS:
	switch ((word) r->DR_ax) {
	case PGST_POWER_ON_WARNINGS:
	case PGST_POLL_WARNINGS:
	    r->DR_ax = 0;
	    r->DR_bx = 0xffff;	/* mask PowerWarnings or PW_CUSTOM_1 */
	    return FALSE;
	case PGST_STATUS:
	    r->DR_ax = r->DR_bx = 0;
	    return FALSE;
	default:
	    return TRUE;
	}
    case DR_POWER_DEVICE_ON_OFF:
	PowerDeviceOnOff(r);
	return FALSE;
    default:
	return TRUE;
    }
}
