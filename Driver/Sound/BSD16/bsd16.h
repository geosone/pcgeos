/*
 * bsd16.h -- the BestSound Sound Blaster 16 driver (bsd16.geo), Port32:
 * the C port of manager.asm, bsconst.def, bserror.def and bstimer.asm
 * (Dirk Lausecker, Breadbox).  One C file per asm file: bsstrate
 * (strategy, devices), bsinit (the board), bsregs (FM register writes),
 * bsdelay (the 8253's timer 2 as a microsecond clock), bsint (the data
 * of the board, the interrupt), bsvoice (9 FM voices), bsdac (the DAC),
 * bsstream (the DAC's stream), bswav (the secondary DMA buffer and the
 * interrupt of the DAC), bsmixer (the mixer chip), bsrecord (recording),
 * bsnwav (NewWave play).  bserror.asm had no code.
 *
 * The board is programmed as the asm did, through ghal_io (dos32): the
 * DSP at the base port (BLASTER A, I, D and H; the [sound] section of
 * the ini file Address, Irq and Dma after it), the FM chip (OPL2) at
 * base + 8, the mixer at base + 4.  What Port32 does otherwise:
 *
 *   - the interrupt is a GHAL_IRQ_HW handler: GHAL unmasks the line,
 *     runs the handler inside ghal_crit and sends the end of
 *     interrupt (the asm hooked the vector, switched to a stack of its
 *     own, BSCreateStack, and sent the end itself);
 *   - the secondary buffer of the DAC, of recording and of NewWave
 *     (bufferHandle/bufferSegment in the asm: MemAlloc'd, then moved
 *     out of 64K page crossings by BSDMAGrenzen) is a block of
 *     conventional memory (ghal_dos_mem_alloc, GHAL_DOS_MEM_DMA) that
 *     does not cross a 64K page: the 8237 reads and writes it as it did;
 *     the callers get it as a pointer (DR_farPtr);
 *   - the stream's size comes from the stream (SD_max), not from dx;
 *   - the registers of the functions of the two new function groups
 *     (mixer, recording, NewWave) are DriverRegs fields of the same
 *     names (DR_ax ... DR_dx; the asm's ax:bx, dx:ax and so on far
 *     pointers are DR_farPtr); each function below says which.
 *
 * Not ported: BSCreateStack/BSFreeStack (the interrupt's own stack),
 * BSDMAGrenzen (the buffer is not moved over a page), BSECInit,
 * BSECTest, BSECTestStream (EC checks of the segment registers of the
 * asm), SBDOutput and MyBreak (Swat break points).
 */
#ifndef BSD16_H
#define BSD16_H

#include <geos.h>
#include <geosdriver.h>
#include <ec.h>
#include <ghal.h>
#include <sound.h>
#include <Internal/soundDrv.h>
#include <Internal/strDrInt.h>
#include <Internal/DMADrv.h>
#include <timer.h>
#include "bsInstruments.h"

/* the extensions of the sound driver (dirksnd.h): the function numbers
 * of the mixer, recording and NewWave, the DAC formats of BestSound */
#undef DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT
#include <dirksnd.h>

/* -------------------------------------------------------------- the DSP */

#define DSP_RESET_OK			0xaa
#define DSP_DIRECT_PCM_MODE		0x10
#define DSP_DMA_PCM_MODE		0x14
#define DSP_DMA_4_TO_1_ADPCM_MODE	0x16
#define DSP_DMA_4_TO_1_REF_MODE		0x17
#define DSP_DMA_PCM_AI_MONO_LOW		0x1c
#define DSP_DMA_PCM_AI_MONO_HIGH	0x90	/* AI Highspeed */
#define DSP_SET_RATE_DIVISOR		0x40
#define DSP_SET_SAMPLE_RATE		0x41
#define DSP_SET_INPUT_RATE		0x42
#define DSP_SET_BLOCK_SIZE		0x48
#define DSP_DMA_2_TO_1_ADPCM_MODE	0x74
#define DSP_DMA_2_TO_1_REF_MODE		0x75
#define DSP_DMA_3_TO_1_ADPCM_MODE	0x76
#define DSP_DMA_3_TO_1_REF_MODE		0x77
#define DSP_DMA_HIGH_SPEED		0x91	/* Singlecycle */
#define DSP_DMA_8_BIT_AI		0xc0
#define DSP_8BIT_OUTPUT			0xc6
#define DSP_16BIT_OUTPUT		0xb6
#define DSP_8BIT_INPUT			0xce
#define DSP_16BIT_INPUT			0xbe
#define DSP_MODE_8BIT_MONO		0x00
#define DSP_MODE_8BIT_STEREO		0x20
#define DSP_MODE_16BIT_MONO		0x10
#define DSP_MODE_16BIT_STEREO		0x30
#define DSP_EXIT_AI8			0xda
#define DSP_EXIT_AI16			0xd9
#define DSP_DMA_HALT			0xd0
#define DSP_TURN_ON_SPEAKER		0xd1
#define DSP_TURN_OFF_SPEAKER		0xd3
#define DSP_DMA_CONTINUE		0xd4
#define DSP_EXIT_AUTOINIT		0xda
#define DSP_GET_VERSION			0xe1
#define DSP_RECORD_DIRECT		0x20
#define DSP_RECORD_PCM_INPUT_AI		0x2c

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
#define SB_DSP_ACK_HIGH_DMA	0xf	/* dspReadHighStatus: 16-bit DMA */

/* mixer registers */
#define MIXER_RESET		0x00
#define MIXER_VOICE_VOLUME	0x04
#define MIXER_MIC_MIXING	0x0a
#define MIXER_FILTER		0x0c
#define MIXER_OUTPUT		0x0e
#define MIXER_MASTER_VOLUME	0x22
#define MIXER_FM_VOLUME		0x26
#define MIXER_CD_VOLUME		0x28
#define MIXER_LINE_VOLUME	0x2e
#define MIXER_INTERRUPT_STATUS	0x82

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
#define DEFAULT_IRQ_LEVEL		5
#define DEFAULT_DMA_CHANNEL		1
#define DEFAULT_HIGH_DMA_CHANNEL	5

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

/* ------------------------------------------- the states (bswav, bsrecord,
 * bsnwav): bsStatus of the board, dacStatus of the DAC */

#define BS_STATE_IDLE		0
#define BSREC_STATE_PREPARE	1
#define BSREC_STATE_RUN		2
#define BSNW_PLAY_PREPARE	3
#define BSNW_PLAY_RUN		4
#define BSREC_STATE_GET_RMS	5

#define BSD_MAX_RATE		44100
#define BSD_MAX_BITS		16
#define BSD_MAX_CHANNELS	2
#define BSD_STEREO_TOGGLE	0	/* the channels are not swapped */

/* FatalErrors (bserror.def) */
enum {
    ILLEGAL_CHANNEL_VALUE = 0,
    ILLEGAL_VOICE,
    BAD_VOICE_SELECT,
    BAD_VOICE_PATCH,
    CORRUPTED_VOICE_LIST,
    UNSUPORTED_DAC_FORMAT,
    ERROR_RESETING_DSP
};

/* --------------------------------------------------------- bsint.c */

extern byte ourFMRegisterMap[FM_REGISTER_MAP_SIZE];
extern Boolean SBDValidFMRegister(byte reg);
extern void SBDDACEndOfDMATransfer(void *ctx);

/* -------------------------------------------------------- bsdac.c */

extern word basePortAddress;
extern word baseInterruptLevel;
extern word baseDMAChannel;
extern word readStatusPort;
extern word readDataPort;
extern word writeStatusPort;
extern word writeDataPort;
extern byte isrunning;
extern byte streamState;
extern StreamToken streamSegment;	/* the stream attached, or 0 */
extern word dataOnStream;
extern byte DSPFormatCommand;
extern word streamSize;
extern word sampleRate;
extern void SBDWriteDSP(byte value, byte times);
extern byte SBDReadDSP(byte times);
extern Boolean SBDDACSetSample(DriverRegs *r);
extern void SBDDACCheckSample(DriverRegs *r);
extern Boolean SBDDACAttachToStream(DriverRegs *r);
extern void SBDDACDettachFromStream(DriverRegs *r);
extern void SBDDACResetADPCM(DriverRegs *r);
extern void SBDDACFlushDAC(DriverRegs *r);

/* -------------------------------------------------------- bsinit.c */

extern word numOfVoices;
extern word numOfDACs;
extern DriverStrategy *DMADriver;
extern ghal_irq_source *dmaInterrupt;
extern Boolean SBDInitBoard(void);
extern Boolean SBDInitChipDSP(void);
extern void SBDExitDriver(void);
extern Boolean SBDSuspend(DriverRegs *r);
extern Boolean SBDUnsuspend(void);
extern Boolean SBDTestDevice(DriverRegs *r);
extern Boolean SBDSetDevice(DriverRegs *r);

/* -------------------------------------------------------- bsregs.c */

extern void SBDWriteFMReg(byte reg, byte value, byte mode);

/* ------------------------------------------------------- bsdelay.c */

extern void InitMicroTimer(void);
extern void MicroDelay(word ticks);

/* ------------------------------------------------------- bsvoice.c */

extern void SBDVoiceOn(word freq, word volume, word voice);
extern Boolean SBDChangeEnvelope(word table, word patch, word voice);
extern void SBDVoiceOff(word voice);
extern void SBDVoiceSilence(word voice);

/* ------------------------------------------------------ bsstream.c */

extern StreamToken notifyStream;
extern void _pascal SBDDACReadNotification(word data, word count,
					   word side);

/* --------------------------------------------------------- bswav.c */

/* the secondary buffer, the 8237's block: bufferSegment of the asm is
 * secBuf.segment, bufferHandle is secBuf.ptr != NULL */
extern ghal_dos_mem secBuf;
extern word bufferLen;
extern word bufferO2;
extern word bufferP2;
extern word bufferFree;
extern word bufferMax;
extern byte dacStatus;
extern byte endeFlag;
extern byte blockISR;
extern word DSPVersion;
extern byte hsFlag;
extern byte bsInterleave;
extern byte singleCommand;
extern byte stopCommand;
extern word tempDMAChannel;
extern word highDMAChannel;
extern void BSPrepareMode(void);
extern Boolean BSSecondAlloc(word len);
extern Boolean BSSetSamplerate(void);
extern void BSGetDSPVersion(void);
extern void BSSingletransfer(word count);
extern word BSSecondWrite(StreamData *sd, word *si, word count);
extern void BSAutoInitStart(void);
extern void BSDACISR(void);
extern void BSFillRest(word count);
extern void BSSecondUnlock(void);
extern Boolean ProgramDMADriver(word len, word mode);
extern word BSDischargeStream(word count);
extern void BSPumpStream(void);
extern void BSResetDMA(void);

/* ------------------------------------------------------ bsrecord.c */

extern byte bsStatus;
extern word bsRecSamplerate;
extern byte bsRecChannels;
extern byte bsRecBits;
extern volatile byte bsRecDataFlag;
extern volatile byte bsRecDataHalf;
extern void BSDRecGetMaxProperties(DriverRegs *r);
extern void BSDRecGetData(DriverRegs *r);
extern void BSRECISR(void);
extern void BSDStopRecOrPlay(void);
extern void BSDRecStartRecording(DriverRegs *r);
extern void BSDRecSetSampling(DriverRegs *r);
extern void BSRecordGetRMSValue(DriverRegs *r);

/* ------------------------------------------------------- bsnwav.c */

extern byte bsOptions;
extern byte bsPause;
extern void BSDNWSetPause(DriverRegs *r);
extern void BSDNWGetStatus(DriverRegs *r);
extern void BSDNWStartPlay(DriverRegs *r);
extern void BSDNWGetAIState(DriverRegs *r);
extern void BSNWISR(void);

/* ------------------------------------------------------- bsmixer.c */

extern Boolean BSMixerGetCap(DriverRegs *r);
extern Boolean BSMixerGetValue(DriverRegs *r);
extern Boolean BSMixerSetValue(DriverRegs *r);
extern Boolean BSMixerSetDefault(DriverRegs *r);
extern Boolean BSMixerTokenToText(DriverRegs *r);
extern Boolean BSMixerSpecValue(DriverRegs *r);
extern void BSMixerGetSubToken(DriverRegs *r);

#endif /* BSD16_H */
