/*
 * standard.h -- the standard sound driver (standard.geo), the PC
 * speaker, Port32: the C port of standardManager.asm, standard.def,
 * standardConstant.def and standardPCChips.def.  standardStrategy.c
 * has the strategy routine and the device, pcCode.c the speaker.
 *
 * One voice, a square wave of the 8253's timer 2 through the 8255's
 * port B to the speaker, through ghal_io (dos32).  No DAC.
 */
#ifndef STANDARD_H
#define STANDARD_H

#include <geos.h>
#include <geosdriver.h>
#include <ghal.h>
#include <sound.h>
#include <Internal/soundDrv.h>

/* the 8255: port B (PBBits) */
#define I8255_PORT_B		0x61
#define PBB_SPKR_ENBL		0x02	/* timer output to the speaker */
#define PBB_GATE2		0x01	/* timer 2 counts */
#define SPKR_ON			(PBB_SPKR_ENBL | PBB_GATE2)
#define SPKR_OFF		((byte) ~SPKR_ON)

/* the 8253 */
#define I8253_COUNTER2		0x42
#define I8253_MODE		0x43
#define COUNTER_TICKS		1193180
/* TControl: TTimers, TReadLoad, TModes, TCodes */
#define TT_TIMER_2		0x80
#define TRL_LATCH		0x00
#define TRL_WORD		0x30
#define TM_RATE_GEN		0x04
#define TM_SQUARE_WAVE		0x06
#define TC_BINARY		0x00

/* HARDWARE_TYPE STANDARD_PC: a minimum frequency, no maximum; no low
 * frequency escape (SUPPORT_LOW_FREQ_FLAG 0) */
#define MINIMUM_FREQUENCY	19

/* pcCode.c */
extern void SPCInitFM(void);
extern void SPCVoiceOn(word freq, word volume, word voice);
extern void SPCVoiceOff(word voice);
extern void SPCEnvelope(word voice);
extern void SPCDeviceCapability(DriverRegs *r);

#endif /* STANDARD_H */
