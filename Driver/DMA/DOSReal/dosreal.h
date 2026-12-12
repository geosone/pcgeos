/*
 * dosreal.h -- the DMA driver for DOS (dosreal.geo), Port32: the C port
 * of dosrealManager.asm, dosrealConstants.def and DMAError.def.  The
 * functions are DMADrv.h's; dosrealStrategy.c has the strategy routine
 * and the initialization, dosrealDMA.c the functions on the 8237s.
 *
 * The driver programs the 8237 DMA controllers of the PC (one on a PC,
 * two on an AT) itself, through ghal_io (dos32).  The buffers are
 * conventional memory, given as real-mode segment and offset: their
 * linear address is their physical address (DPMI hosts map the first
 * megabyte 1:1; ghal_dos_mem_alloc says so), the page and address the
 * asm computed from the segment are right as they were.
 */
#ifndef DOSREAL_H
#define DOSREAL_H

#include <geos.h>
#include <geosdriver.h>
#include <ec.h>
#include <ghal.h>
#include <Internal/DMADrv.h>

/* the 8237s' ports (DMADrv.def): per channel the page, count and
 * address (offset) register */
#define CHANNEL_ZERO_OFFSET	0x00
#define CHANNEL_ZERO_COUNT	0x01
#define CHANNEL_ZERO_PAGE	0x87
#define CHANNEL_ONE_OFFSET	0x02
#define CHANNEL_ONE_COUNT	0x03
#define CHANNEL_ONE_PAGE	0x83
#define CHANNEL_TWO_OFFSET	0x04
#define CHANNEL_TWO_COUNT	0x05
#define CHANNEL_TWO_PAGE	0x81
#define CHANNEL_THREE_OFFSET	0x06
#define CHANNEL_THREE_COUNT	0x07
#define CHANNEL_THREE_PAGE	0x82
/* channels 4-7 only on an AT; 4 cascades the first chip */
#define CHANNEL_FOUR_OFFSET	0xc0
#define CHANNEL_FOUR_COUNT	0xc2
#define CHANNEL_FOUR_PAGE	0x8f
#define CHANNEL_FIVE_OFFSET	0xc4
#define CHANNEL_FIVE_COUNT	0xc6
#define CHANNEL_FIVE_PAGE	0x8b
#define CHANNEL_SIX_OFFSET	0xc8
#define CHANNEL_SIX_COUNT	0xca
#define CHANNEL_SIX_PAGE	0x89
#define CHANNEL_SEVEN_OFFSET	0xcc
#define CHANNEL_SEVEN_COUNT	0xce
#define CHANNEL_SEVEN_PAGE	0x8a

/* the command ports */
#define PC_CONTROLLER_COMMAND	0x08
#define PC_SINGLE_REQUEST	0x09
#define PC_SINGLE_REQUEST_MASK	0x0a
#define PC_CHANNEL_MODE		0x0b
#define PC_CLEAR_FLIP_FLOP	0x0c
#define PC_MASTER_CLEAR		0x0d
#define PC_CLEAR_MASK		0x0e
#define PC_ALL_REQUEST_MASK	0x0f
#define AT_CONTROLLER_COMMAND	0xd0
#define AT_SINGLE_REQUEST	0xd2
#define AT_SINGLE_REQUEST_MASK	0xd4
#define AT_CHANNEL_MODE		0xd6
#define AT_CLEAR_FLIP_FLOP	0xd8
#define AT_MASTER_CLEAR		0xda
#define AT_CLEAR_MASK		0xdc
#define AT_ALL_REQUEST_MASK	0xde

/* FatalErrors (DMAError.def) */
enum {
    BAD_DMA_RELEASE_MASK = 0,
    BAD_DMA_DISABLE_MASK,
    BAD_DMA_ENABLE_MASK,
    BAD_DMA_TRANSFER_MODE,
    BAD_DMA_CHANNEL,
    ODD_BYTE_COUNT_FOR_AT_DMA
};

/* dosrealDMA.c */
extern byte dmaChannelUsage;	/* channels given to clients */
extern byte dmaRunningOnAt;	/* two DMA chips */

extern void DOSRDMARequest(DriverRegs *r);
extern void DOSRDMARelease(DriverRegs *r);
extern void DOSRDMADisable(DriverRegs *r);
extern void DOSRDMAEnable(DriverRegs *r);
extern Boolean DOSRDMACheckTC(DriverRegs *r);
extern void DOSRDMATransfer(DriverRegs *r);
extern void DOSRDMAStop(DriverRegs *r);

#endif /* DOSREAL_H */
