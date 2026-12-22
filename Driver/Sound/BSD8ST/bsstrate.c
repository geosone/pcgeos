/*
 * bsstrate.c -- the strategy routine of the BestSound Sound Blaster Pro
 * driver, its devices and capabilities (the C port of bsstrate.asm).
 *
 * The device table (SoundExtendedInfoSegment) is DriverDevices, of which
 * the kernel makes the resource in DEIS_resource (CInclude/geosdriver.h);
 * the driver looks names up in its own arrays.  The asm's jump table
 * has the functions of the sound driver (DR_INIT ... the DAC's flush),
 * then those of BestSound (dirksnd.h): the mixer (DRE_BSMIXER_*),
 * recording (DRE_BSREC_*, DRE_STOP_REC_OR_PLAY) and NewWave play
 * (DRE_BSNWAV_*; set sampling, max properties and stop are those of
 * recording).  The registers of the BestSound functions are named at
 * each; DRE_BSNWAV_SECOND_ALLOC returns the secondary buffer: DR_farPtr
 * its address, DR_cx its size, DR_ax its real-mode segment, DR_dx 0.
 *
 * The numbers of the asm's table that are not functions (the table had
 * nothing at their place), DRE_SOUND_DAC_IS_DAC_EMPTY among them, do
 * nothing and tell no error.
 */
#include "bsd8st.h"

const char *const soundBoardNames[] = {
    "Soundblaster Pro (or compatible)"
};
const word soundNumBoards = sizeof(soundBoardNames) /
    sizeof(soundBoardNames[0]);

/* SoundBoardInfoTable: SoundWordOfData <1,1,1> */
const word soundBoardInfoTable[] = {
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

/* BSDNWAllocSecBuf: the buffer of DR_cx bytes made (the sampling set
 * before decides the DMA channel) */
static void BSDNWAllocSecBuf(DriverRegs *r)
{
    (void) BSSecondAlloc((word) r->DR_cx);
    r->DR_farPtr = secBuf.ptr;
    r->DR_ax = secBuf.segment;
    r->DR_cx = bufferLen;
    r->DR_dx = 0;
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
    case DRE_BSMIXER_GET_CAP:
	return BSMixerGetCap(r);
    case DRE_BSMIXER_GET_VALUE:
	return BSMixerGetValue(r);
    case DRE_BSMIXER_SET_VALUE:
	return BSMixerSetValue(r);
    case DRE_BSMIXER_SET_DEFAULT:
	return BSMixerSetDefault(r);
    case DRE_BSMIXER_TOKEN_TO_TEXT:
	return BSMixerTokenToText(r);
    case DRE_BSMIXER_SPEC_VALUE:
	return BSMixerSpecValue(r);
    case DRE_BSMIXER_GET_SUB_TOKEN:
	BSMixerGetSubToken(r);
	return FALSE;
    case DRE_BSREC_GET_RMS_VALUE:
	BSRecordGetRMSValue(r);
	return FALSE;
    case DRE_BSREC_SET_SAMPLING:
	BSDRecSetSampling(r);
	return FALSE;
    case DRE_BSREC_START_RECORDING:
	BSDRecStartRecording(r);
	return FALSE;
    case DRE_STOP_REC_OR_PLAY:
	BSDStopRecOrPlay();
	return FALSE;
    case DRE_BSREC_GET_DATA:
	BSDRecGetData(r);
	return FALSE;
    case DRE_BSREC_GET_MAX_PROPERTIES:
	BSDRecGetMaxProperties(r);
	return FALSE;
    case DRE_BSNWAV_SECOND_ALLOC:
	BSDNWAllocSecBuf(r);
	return FALSE;
    case DRE_BSNWAV_GET_STATUS:
	BSDNWGetStatus(r);
	return FALSE;
    case DRE_BSNWAV_START_PLAY:
	BSDNWStartPlay(r);
	return FALSE;
    case DRE_BSNWAV_GET_AI_STATE:
	BSDNWGetAIState(r);
	return FALSE;
    case DRE_BSNWAV_SET_PAUSE:
	BSDNWSetPause(r);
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
