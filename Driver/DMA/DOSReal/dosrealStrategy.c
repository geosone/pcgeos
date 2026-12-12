/*
 * dosrealStrategy.c -- the strategy routine and the initialization of
 * the DOS DMA driver (the C port of dosrealStrategy.asm).
 *
 * In DOS's real mode logical addresses are physical ones and DOS does
 * not take the DMA controller for VDS: the driver programs the 8237s
 * itself.  Port32 (dos32): the buffers are conventional memory, mapped
 * 1:1 (dosreal.h).
 */
#include "dosreal.h"
#include <system.h>

/* DOSRDMAInit: two interrupt controllers, so two DMA chips (an AT):
 * channel 4 cascades the first chip; on a PC channels 4-7 are not
 * there */
static void Init(void)
{
    dmaRunningOnAt = (byte) (SysGetConfig() & SCF_2ND_IC);
    dmaChannelUsage = dmaRunningOnAt ? 0x10 : 0xf0;
}

static Boolean Strategy(word fn, DriverRegs *r)
{
    switch (fn) {
    case DR_INIT:
	Init();
	break;
    case DR_EXIT:
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	break;
    case DR_REQUEST_CHANNEL:
	DOSRDMARequest(r);
	break;
    case DR_RELEASE_CHANNEL:
	DOSRDMARelease(r);
	break;
    case DR_DISABLE_DMA_REQUESTS:
	DOSRDMADisable(r);
	break;
    case DR_ENABLE_DMA_REQUESTS:
	DOSRDMAEnable(r);
	break;
    case DR_CHECK_TC_REACHED:
	return DOSRDMACheckTC(r);
    case DR_START_DMA_TRANSFER:
	DOSRDMATransfer(r);
	break;
    case DR_STOP_DMA_TRANSFER:
	DOSRDMAStop(r);
	break;
    }
    return FALSE;
}

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(Strategy), 0, DRIVER_TYPE_DMA
};
