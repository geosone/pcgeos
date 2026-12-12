/*
 * standardStrategy.c -- the strategy routine of the standard sound
 * driver and its device (the C port of standardStrategy.asm).
 *
 * The device table (SoundExtendedInfoSegment: "Standard PC Speaker
 * (PC/AT)", SoundWordOfData timer 2 and synth) is DriverDevices, of
 * which the kernel makes the resource in DEIS_resource
 * (CInclude/geosdriver.h); DRE_TEST_DEVICE and DRE_SET_DEVICE look the
 * name up in it as the asm's EnumerateDevice did.  The functions from
 * the mixer's on (DRE_SOUND_MIXER_GET_MASTER_VOLUME) are not the
 * driver's: nothing done, no error.
 */
#include "standard.h"

static const char *const soundChipNames[] = {
    "Standard PC Speaker (PC/AT)"
};
#define NUM_CHIPS	(sizeof(soundChipNames) / sizeof(soundChipNames[0]))

/* SoundChipInfoTable: SoundWordOfData <1,1,0> */
const word soundChipInfoTable[NUM_CHIPS] = {
    SWOD_USES_TIMER_2 | SWOD_IS_SYNTH_DEVICE
};

/* the SoundExtendedInfoSegment of the asm, made by the kernel
 * (CInclude/geosdriver.h) */
const DriverDeviceTable DriverDevices = {
    NUM_CHIPS, soundChipNames, soundChipInfoTable
};

/* EnumerateDevice: the name in DR_dsSi compared with each device's, as
 * long as it is; FALSE if found, else DP_INVALID_DEVICE in ax, di 0 */
static Boolean EnumerateDevice(DriverRegs *r)
{
    const char *name = r->DR_dsSi;
    word len = 0, i, k;

    if (name)
	while (name[len])
	    len++;
    for (i = 0; i < NUM_CHIPS; i++) {
	const char *d = soundChipNames[i];

	for (k = 0; k < len && d[k] == name[k]; k++)
	    ;
	if (k == len)
	    return FALSE;
    }
    r->DR_ax = (word) DP_INVALID_DEVICE;
    r->DR_di = 0;
    return TRUE;
}

static Boolean Strategy(word fn, DriverRegs *r)
{
    switch (fn) {
    case DR_INIT:			/* SPCInit */
    case DR_EXIT:
    case DR_SUSPEND:			/* SPCSuspend */
    case DR_UNSUSPEND:
	SPCInitFM();
	return FALSE;
    case DRE_TEST_DEVICE:		/* SPCTest */
	if (EnumerateDevice(r))
	    return TRUE;
	r->DR_ax = DP_CANT_TELL;
	return FALSE;
    case DRE_SET_DEVICE:		/* SPCSet */
	if (EnumerateDevice(r))
	    return TRUE;
	SPCInitFM();
	return FALSE;
    case DRE_SOUND_QUERY_DEVICE_CAPABILITY:
	SPCDeviceCapability(r);
	return FALSE;
    case DRE_SOUND_VOICE_ON:
	SPCVoiceOn((word) r->DR_ax, (word) r->DR_bx, (word) r->DR_cx);
	return FALSE;
    case DRE_SOUND_VOICE_OFF:
    case DRE_SOUND_VOICE_SILENCE:
	SPCVoiceOff((word) r->DR_cx);
	return FALSE;
    case DRE_SOUND_SET_ENVELOPE:
	SPCEnvelope((word) r->DR_cx);
	return FALSE;
    case DRE_SOUND_DAC_ATTACH_TO_STREAM:	/* SPCError: no DAC */
	return TRUE;
    case DRE_SOUND_DAC_SET_SAMPLE_RATE_AND_FORMAT:	/* SPCSampleRate */
    case DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT:
	r->DR_cx = 0;
	r->DR_dx = 0;
	return FALSE;
    default:				/* SPCDoNothing, the mixer's */
	return FALSE;
    }
}

DriverExtendedInfoStruct DriverTable = {
    { DRIVER_STRATEGY(Strategy), DA_HAS_EXTENDED_INFO, DRIVER_TYPE_SOUND },
    0
};
