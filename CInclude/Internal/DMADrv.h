/*
 * DMADrv.h -- the functions of a DMA driver (the C form of
 * Include/Internal/DMADrv.def), for the drivers that use ISA DMA (the
 * Sound Blaster driver, Driver/Sound/SoundBlaster) and the DMA driver
 * in C (Driver/DMA/DOSReal, dosreal.geo).
 *
 * A DMA driver is a driver with a strategy routine of geosdriver.h; the
 * registers are those of DMADrv.def (dl, dh: the low and high byte of
 * DR_dx; channel masks: bit n is channel n):
 *
 *   DR_REQUEST_CHANNEL		dl mask of the channels wanted;
 *				out: dl the ones not granted (0: all)
 *   DR_RELEASE_CHANNEL		dl mask of the channels given back
 *   DR_DISABLE_DMA_REQUESTS	dl mask of the channels to mask
 *   DR_ENABLE_DMA_REQUESTS	dl mask of the channels to unmask
 *   DR_CHECK_TC_REACHED	dl channel (not supported: EC error)
 *   DR_START_DMA_TRANSFER	DR_bx:DR_si the buffer as a real-mode
 *				segment and offset (Port32: conventional
 *				memory, ghal_dos_mem_alloc), DR_cx its
 *				length - 1 (the count register), dl
 *				the channel, dh the ModeRegisterMask;
 *				out: DR_cx the length programmed
 *   DR_STOP_DMA_TRANSFER	dl the channel; out: DR_cx the count
 *				left (bytes)
 *
 * The caller holds ghal_crit around the calls (the asm: INT_OFF).
 */
#ifndef DMADRV_H
#define DMADRV_H

#include <driver.h>
#include <geosdriver.h>

#define DMA_PROTO_MAJOR		(DRIVER_PROTO_MAJOR + 1)
#define DMA_PROTO_MINOR		(DRIVER_PROTO_MINOR + 0)

/* the asm had no DRIVER_TYPE_DMA: it used DRIVER_TYPE_OUTPUT */
#define DRIVER_TYPE_DMA		DRIVER_TYPE_OUTPUT

/* DMADriverFunction (DriverFunction + 2 ...) */
#define DR_REQUEST_CHANNEL		8
#define DR_RELEASE_CHANNEL		10
#define DR_DISABLE_DMA_REQUESTS		12
#define DR_ENABLE_DMA_REQUESTS		14
#define DR_CHECK_TC_REACHED		16
#define DR_START_DMA_TRANSFER		18
#define DR_STOP_DMA_TRANSFER		20

/* DMATransferMode */
#define DMATM_DEMAND_TRANSFER		0
#define DMATM_SINGLE_TRANSFER		1
#define DMATM_BLOCK_TRANSFER		2
#define DMATM_CASCADE_TRANSFER		3
/* DMATransferDirection */
#define DMATD_VERIFY			0
#define DMATD_WRITE			1
#define DMATD_READ			2

/* ModeRegisterMask: MRM_mode:2, MRM_decrement:1, MRM_autoInit:1,
 * MRM_rw:2, :2 (the 8237's mode register without the channel) */
typedef ByteFlags ModeRegisterMask;
#define MRM_MODE_OFFSET		6
#define MRM_DECREMENT		0x20
#define MRM_AUTO_INIT		0x10
#define MRM_RW_OFFSET		2
#define MODE_REGISTER_MASK(mode, dec, autoInit, rw) \
    ((ModeRegisterMask) (((mode) << MRM_MODE_OFFSET) | \
			 ((dec) ? MRM_DECREMENT : 0) | \
			 ((autoInit) ? MRM_AUTO_INIT : 0) | \
			 ((rw) << MRM_RW_OFFSET)))

/* MaskRegisterMask: :5, MRM_disable:1, MRM_channel:2 */
#define MRM_DISABLE		0x04
#define MRM_CHANNEL		0x03

#endif /* DMADRV_H */
