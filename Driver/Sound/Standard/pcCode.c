/*
 * pcCode.c -- the PC speaker (the C port of pcCode.asm): the 8253's
 * timer 2 as a square wave of the note's frequency, the 8255 switching
 * it to the speaker.
 */
#include "standard.h"

static word currentFrequency;

static void SpeakerOff(void)
{
    ghal_io_out8(I8255_PORT_B, (byte) (ghal_io_in8(I8255_PORT_B) & SPKR_OFF));
}

static void SpeakerOn(void)
{
    ghal_io_out8(I8255_PORT_B, (byte) (ghal_io_in8(I8255_PORT_B) | SPKR_ON));
}

/* SPCInitFM: the speaker off, timer 2 a square wave of the longest
 * period */
void SPCInitFM(void)
{
    SpeakerOff();
    ghal_io_out8(I8253_MODE, TT_TIMER_2 | TRL_WORD | TM_SQUARE_WAVE |
		 TC_BINARY);
    ghal_io_out8(I8253_COUNTER2, 0xff);
    ghal_io_out8(I8253_COUNTER2, 0xff);
    currentFrequency = 18;
}

/* SPCVoiceOn: voice 0 only; a note too low or of no volume is not
 * played */
void SPCVoiceOn(word freq, word volume, word voice)
{
    word div;

    if (voice != 0)
	return;
    if (freq < MINIMUM_FREQUENCY)
	return;
    if (volume == 0)
	return;
    if (currentFrequency != freq) {
	currentFrequency = freq;
	div = (word) ((dword) COUNTER_TICKS / freq);
	ghal_io_out8(I8253_MODE, TT_TIMER_2 | TRL_WORD | TM_SQUARE_WAVE |
		     TC_BINARY);
	ghal_io_out8(I8253_COUNTER2, (byte) div);
	ghal_io_out8(I8253_COUNTER2, (byte) (div >> 8));
    }
    SpeakerOn();
}

/* SPCVoiceOff (also VOICE_SILENCE) */
void SPCVoiceOff(word voice)
{
    if (voice == 0)
	SpeakerOff();
}

/* SPCEnvelope: no envelopes; the voice stops */
void SPCEnvelope(word voice)
{
    if (voice == 0)
	SpeakerOff();
}

/* SPCDeviceCapability: a tone generator of one voice, no DAC */
void SPCDeviceCapability(DriverRegs *r)
{
    r->DR_ax = 1;
    r->DR_bx = SEF_NO_FORMAT;
    r->DR_cx = SDNC_NO_NOISE | SDWFC_NONE | SDTC_TONE_GENERATOR | SDEC_NONE;
    r->DR_dx = 0;
    r->DR_di = 0;
    r->DR_bp = 0;
    r->DR_si = 0;
    r->DR_farPtr = NULL;
}
