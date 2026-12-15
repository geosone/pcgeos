/*
 * soundblasterStrategy.c -- the strategy routine of the Sound Blaster
 * driver, its devices and capabilities (the C port of
 * soundblasterStrategy.asm).
 *
 * The device table (SoundExtendedInfoSegment) is DriverDevices, of which
 * the kernel makes the resource in DEIS_resource (CInclude/geosdriver.h);
 * the driver looks names up in its own arrays.  The asm's jump table
 * ends with DRE_SOUND_DAC_FLUSH_DAC; the functions from the mixer's on
 * do nothing, DRE_SOUND_DAC_IS_DAC_EMPTY too (the asm jumped past its
 * table; the sound library does not call it).
 */
#include "soundblaster.h"

const char *const soundBoardNames[] = {
    "Sound Blaster 1.0",
    "Sound Blaster 1.5",
    "Sound Blaster Micro Channel"
};
const word soundNumBoards = sizeof(soundBoardNames) /
    sizeof(soundBoardNames[0]);

/* SoundBoardInfoTable: SoundWordOfData <1,1,1> */
const word soundBoardInfoTable[] = {
    SWOD_USES_TIMER_2 | SWOD_IS_SYNTH_DEVICE | SWOD_IS_SAMPLE_DEVICE,
    SWOD_USES_TIMER_2 | SWOD_IS_SYNTH_DEVICE | SWOD_IS_SAMPLE_DEVICE,
    SWOD_USES_TIMER_2 | SWOD_IS_SYNTH_DEVICE | SWOD_IS_SAMPLE_DEVICE
};

/* the SoundExtendedInfoSegment of the asm (CInclude/geosdriver.h) */
const DriverDeviceTable DriverDevices = {
    sizeof(soundBoardNames) / sizeof(soundBoardNames[0]), soundBoardNames,
    soundBoardInfoTable, 0
};

/* SBDDeviceQuery: the voices and DACs found, SBI instruments, ADSR
 * envelopes on a modulator of selectable waves; the DAC on DMA and
 * interrupts; the stream driver's own strategy */
static void SBDDeviceQuery(DriverRegs *r)
{
    r->DR_ax = numOfVoices;
    r->DR_dx = numOfDACs;
    r->DR_bx = SEF_SBI_FORMAT;
    r->DR_cx = SDNC_NO_NOISE | SDWFC_SELECT | SDTC_MODULATOR | SDEC_ADSR;
    r->DR_di = SDDACC_DMA | SDDACC_INT;
    r->DR_bp = 0;
    r->DR_si = 0;
    r->DR_farPtr = NULL;
}

static Boolean SoundStrategy(word fn, DriverRegs *r)
{
    switch (fn) {
    case DR_INIT:
	return SBDInitBoard();
    case DR_EXIT:
	SBDExitDriver();
	return FALSE;
    case DR_SUSPEND:
	return SBDSuspend(r);
    case DR_UNSUSPEND:
	return SBDUnsuspend();
    case DRE_TEST_DEVICE:
	return SBDTestDevice(r);
    case DRE_SET_DEVICE:
	return SBDSetDevice(r);
    case DRE_SOUND_QUERY_DEVICE_CAPABILITY:
	SBDDeviceQuery(r);
	return FALSE;
    case DRE_SOUND_VOICE_ON:
    case DRE_SOUND_VOICE_OFF:
    case DRE_SOUND_VOICE_SILENCE:
    case DRE_SOUND_SET_ENVELOPE: {
	/* the FM chip with interrupts off (the asm's callers had them
	 * off; the sound library calls these from its timer routine) */
	Boolean err = FALSE;

	ghal_crit_enter();
	if (fn == DRE_SOUND_VOICE_ON)
	    SBDVoiceOn((word) r->DR_ax, (word) r->DR_bx, (word) r->DR_cx);
	else if (fn == DRE_SOUND_VOICE_OFF)
	    SBDVoiceOff((word) r->DR_cx);
	else if (fn == DRE_SOUND_VOICE_SILENCE)
	    SBDVoiceSilence((word) r->DR_cx);
	else
	    err = SBDChangeEnvelope((word) r->DR_bx, (word) r->DR_si,
				    (word) r->DR_cx);
	ghal_crit_leave();
	return err;
    }
    case DRE_SOUND_DAC_ATTACH_TO_STREAM:
	return SBDDACAttachToStream(r);
    case DRE_SOUND_DAC_DETTACH_FROM_STREAM:
	SBDDACDettachFromStream(r);
	return FALSE;
    case DRE_SOUND_DAC_SET_SAMPLE_RATE_AND_FORMAT:
	return SBDDACSetSample(r);
    case DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT:
	SBDDACCheckSample(r);
	return FALSE;
    case DRE_SOUND_DAC_RESET_REFERENCE_BYTE:
	SBDDACResetADPCM(r);
	return FALSE;
    case DRE_SOUND_DAC_FLUSH_DAC:
	SBDDACFlushDAC(r);
	return FALSE;
    default:
	return FALSE;
    }
}

DriverExtendedInfoStruct DriverTable = {
    { DRIVER_STRATEGY(SoundStrategy), DA_HAS_EXTENDED_INFO,
      DRIVER_TYPE_SOUND },
    0
};
