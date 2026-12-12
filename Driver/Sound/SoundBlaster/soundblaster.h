/*
 * soundblaster.h -- the Sound Blaster driver (sblaster.geo), Port32: the
 * C port of soundblasterManager.asm, soundblasterConstant.def,
 * soundblasterError.def and soundblasterPCTimer.def.  One C file per asm
 * file: Strategy (the strategy routine, the devices), Init (the board),
 * Register (FM register writes), TimeDelay (the 8253's timer 2 as a
 * microsecond clock), Int (the data of the board, the DMA interrupt),
 * Voice (the 9 FM voices), DAC (the 8-bit DAC on DMA), Stream (the
 * DAC's stream).  soundblasterError.asm had no code.
 *
 * The board is programmed as the asm did, through ghal_io (dos32): the
 * DSP at the base port of BLASTER (A, I, D; default 220h, IRQ 7,
 * DMA 1), the FM chip (OPL2) at base + 8.  What Port32 does otherwise:
 *
 *   - the interrupt of the DAC is a GHAL_IRQ_HW handler (the asm hooked
 *     the vector with SysCatchDeviceInterrupt): GHAL unmasks the line,
 *     runs the handler inside ghal_crit and sends the end of interrupt;
 *   - the DMA driver's buffer: the asm let the 8237 read the stream
 *     itself (a fixed block in conventional memory, auto-initialized
 *     over the whole buffer).  A GEOS block is not DMA-able in Port32:
 *     the driver keeps a mirror of the stream's buffer in conventional
 *     memory (ghal_dos_mem_alloc, GHAL_DOS_MEM_DMA) that the 8237 reads
 *     instead, auto-initialized over it the same way, and copies each
 *     block from the stream into it before the DSP is told to play it;
 *   - the stream's size comes from the stream (SD_max), not from dx;
 *   - instrument tables of the caller's own (bx not IT_STANDARD_TABLE,
 *     a far pointer in the asm) are not supported: the patch is taken
 *     from the standard table, as the host sound driver does.
 */
#ifndef SOUNDBLASTER_H
#define SOUNDBLASTER_H

#include <geos.h>
#include <geosdriver.h>
#include <ec.h>
#include <ghal.h>
#include <sound.h>
#include <Internal/soundDrv.h>
#include <Internal/strDrInt.h>
#include <Internal/DMADrv.h>
#include "sbInstruments.h"

/* -------------------------------------------------------------- the DSP */

#define DSP_RESET_OK			0xaa
#define DSP_DIRECT_PCM_MODE		0x10
#define DSP_DMA_PCM_MODE		0x14
#define DSP_DMA_4_TO_1_ADPCM_MODE	0x16
#define DSP_DMA_4_TO_1_REF_MODE		0x17
#define DSP_SET_RATE_DIVISOR		0x40
#define DSP_SET_BLOCK_SIZE		0x48
#define DSP_DMA_2_TO_1_ADPCM_MODE	0x74
#define DSP_DMA_2_TO_1_REF_MODE		0x75
#define DSP_DMA_3_TO_1_ADPCM_MODE	0x76
#define DSP_DMA_3_TO_1_REF_MODE		0x77
#define DSP_DMA_HIGH_SPEED		0x91
#define DSP_DMA_HALT			0xd0
#define DSP_TURN_ON_SPEAKER		0xd1
#define DSP_TURN_OFF_SPEAKER		0xd3
#define DSP_DMA_CONTINUE		0xd4
#define DSP_GET_VERSION			0xe1

/* SBMap: the board's ports, from its base */
#define SB_FM_STATUS_LEFT	0x0
#define SB_FM_DATA_LEFT		0x1
#define SB_FM_STATUS_RIGHT	0x2
#define SB_FM_DATA_RIGHT	0x3
#define SB_MIXER_ADDRESS	0x4
#define SB_MIXER_DATA		0x5
#define SB_DSP_RESET		0x6
#define SB_FM_STATUS		0x8	/* fmSelect */
#define SB_FM_DATA		0x9
#define SB_DSP_DATA_READ	0xa
#define SB_DSP_DATA_WRITE	0xc	/* dspWriteStatus, dspCommand */
#define SB_DSP_DATA_AVAILABLE	0xe	/* dspReadStatus */

/* delays in ticks of the 8253 (1.19 MHz: TICKS_PER_MICRO is 1) */
#define TIMER_SPEED			1193180
#define TICKS_PER_MICRO			(TIMER_SPEED / 1000000)
#define FM_SELECT_DELAY			4	/* 3.3 micro seconds */
#define FM_WRITE_DELAY			23
#define DSP_RESET_DELAY			3
#define DSP_AFTER_RESET_DELAY		100
#define TICKS_TO_DELAY_AFTER_SELECT	(FM_SELECT_DELAY * TICKS_PER_MICRO)
#define TICKS_TO_DELAY_AFTER_WRITE	(FM_WRITE_DELAY * TICKS_PER_MICRO)
#define TICKS_TO_DELAY_FOR_DSP_RESET	(DSP_RESET_DELAY * TICKS_PER_MICRO)
#define TICKS_TO_DELAY_AFTER_DSP_RESET	(DSP_AFTER_RESET_DELAY * \
					 TICKS_PER_MICRO)

#define NUM_OF_VOICES			9
#define NUM_OF_DACS			1
#define STANDARD_DAC_STREAM_SIZE	8192

#define DEFAULT_BASE_ADDRESS		0x220
#define DEFAULT_IRQ_LEVEL		7
#define DEFAULT_DMA_CHANNEL		1

/* ------------------------------------------------------- the FM chip */

/* FMRegisterWriteMode */
#define FMRWM_ALWAYS		0
#define FMRWM_ONLY_ON_CHANGE	1

/* FMRegisterMap: the chip's registers, each at its number */
#define FMRM_TEST		0x01
#define FMRM_TIMER1		0x02
#define FMRM_TIMER2		0x03
#define FMRM_CONTROL		0x04
#define FMRM_KEYSPLIT		0x08
#define FMRM_TIMBRE		0x20
#define FMRM_TOTAL_LEVEL	0x40
#define FMRM_ATT_DEC		0x60
#define FMRM_SUS_REL		0x80
#define FMRM_FREQ		0xa0
#define FMRM_BLOCK		0xb0
#define FMRM_DRUMS		0xbd
#define FMRM_FEEDBACK		0xc0
#define FMRM_WAVEFORM		0xe0
#define FM_REGISTER_MAP_SIZE	0x100

#define TR_DISTORT_WAVE		0x20	/* TestRegister */
#define OR_KSL			0xc0	/* OutputRegister */
#define FNHR_KEY_ON		0x20	/* FNumberHighRegister */

/* the operator cells of the channels (OperatorCellMap) */
#define DISP_FROM_MOD_TO_CAR		3
#define DISP_FROM_TIMBRE_TO_LEVEL	(FMRM_TOTAL_LEVEL - FMRM_TIMBRE)
#define DISP_FROM_LEVEL_TO_ATTACK	(FMRM_ATT_DEC - FMRM_TOTAL_LEVEL)
#define DISP_FROM_LEVEL_TO_FREQ		(FMRM_FREQ - FMRM_TOTAL_LEVEL)
#define DISP_FROM_FREQ_TO_BLOCK		(FMRM_BLOCK - FMRM_FREQ)
#define DISP_FROM_ATTACK_TO_SUSTAIN	(FMRM_SUS_REL - FMRM_ATT_DEC)
#define DISP_FROM_SUSTAIN_TO_WAVE	(FMRM_WAVEFORM - FMRM_SUS_REL)
#define DISP_FROM_MOD_WAVE_TO_CAR_TIMBRE \
    (FMRM_WAVEFORM - FMRM_TIMBRE - DISP_FROM_MOD_TO_CAR)

/* ------------------------------------------------------- the 8253 */

#define I8255_PORT_B		0x61
#define I8253_COUNTER2		0x42
#define I8253_MODE		0x43
#define TT_TIMER_2		0x80
#define TRL_LATCH		0x00
#define TRL_WORD		0x30
#define TM_RATE_GEN		0x04
#define TC_BINARY		0x00

/* -------------------------------------------------------- the PIC */

#define IC1_CMDPORT		0x20
#define IC_READ_ISR		0x0b

/* FatalErrors (soundblasterError.def) */
enum {
    ILLEGAL_CHANNEL_VALUE = 0,
    ILLEGAL_VOICE,
    BAD_VOICE_SELECT,
    BAD_VOICE_PATCH,
    CORRUPTED_VOICE_LIST,
    UNSUPORTED_DAC_FORMAT,
    ERROR_RESETING_DSP
};

/* ------------------------------------------------- soundblasterInt.c */

extern byte ourFMRegisterMap[FM_REGISTER_MAP_SIZE];
extern word basePortAddress;
extern word baseInterruptLevel;
extern word baseDMAChannel;
extern word readStatusPort;
extern word readDataPort;
extern word writeStatusPort;
extern word writeDataPort;
extern word lastInterruptTransferLength;
extern byte interruptTransferMode;
extern word interruptTransferLength;
extern Boolean SBDValidFMRegister(byte reg);
extern void SBDDACEndOfDMATransfer(void *ctx);

/* ------------------------------------------------- soundblasterInit.c */

extern word numOfVoices;
extern word numOfDACs;
extern DriverStrategy *DMADriver;
extern ghal_irq_source *dmaInterrupt;
extern Boolean SBDInitBoard(void);
extern void SBDExitDriver(void);
extern Boolean SBDSuspend(DriverRegs *r);
extern Boolean SBDUnsuspend(void);
extern Boolean SBDTestDevice(DriverRegs *r);
extern Boolean SBDSetDevice(DriverRegs *r);

/* --------------------------------------------- soundblasterRegister.c */

extern void SBDWriteFMReg(byte reg, byte value, byte mode);

/* -------------------------------------------- soundblasterTimeDelay.c */

extern void InitMicroTimer(void);
extern void MicroDelay(word ticks);

/* ---------------------------------------------- soundblasterVoice.c */

extern void SBDVoiceOn(word freq, word volume, word voice);
extern Boolean SBDChangeEnvelope(word table, word patch, word voice);
extern void SBDVoiceOff(word voice);
extern void SBDVoiceSilence(word voice);

/* ------------------------------------------------ soundblasterDAC.c */

/* the conventional memory the 8237 reads: the mirror of the stream's
 * buffer */
extern ghal_dos_mem dmaBuffer;
extern word dmaBufferPos;	/* where the next block starts in it */
extern byte DSPFormatCommand;
extern word maxTransferSize;
extern void SBDWriteDSP(byte value, byte times);
extern byte SBDReadDSP(byte times);
extern Boolean SBDDACSetSample(DriverRegs *r);
extern void SBDDACCheckSample(DriverRegs *r);
extern Boolean SBDDACAttachToStream(DriverRegs *r);
extern void SBDDACDettachFromStream(DriverRegs *r);
extern void SBDDACResetADPCM(DriverRegs *r);
extern void SBDDACFlushDAC(DriverRegs *r);
extern void SBDDACDMANextBlock(byte command, word length);

/* --------------------------------------------- soundblasterStream.c */

extern StreamToken streamSegment;	/* the stream attached, or 0 */
extern word dataOnStream;
extern StreamToken notifyStream;
extern void _pascal SBDDACReadNotification(word data, word count,
					   word side);

#endif /* SOUNDBLASTER_H */
