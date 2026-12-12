/*
 * soundblasterInit.c -- the board set up (the C port of
 * soundblasterInit.asm): its settings from BLASTER, the DSP reset, the
 * DMA driver loaded, the DAC's interrupt hooked, the FM chip
 * initialized; exit, suspend and the device functions.
 *
 * Port32:
 *   - the DAC's interrupt is a GHAL_IRQ_HW handler, attached once (the
 *     asm hooked the vector again at each initialization) and detached
 *     at DR_EXIT with the conventional memory of the DAC freed (the asm
 *     left the vector to the unloaded driver);
 *   - the DSP's ports are the base plus their offsets at each
 *     initialization: the asm added the base to them again at every
 *     one (DRE_SET_DEVICE, DR_UNSUSPEND after DR_INIT), which moved them
 *     off the board;
 *   - DR_SUSPEND's refusal goes to DR_farPtr (the asm: cx:dx);
 *   - the DMA driver is dosreal.geo in EC builds too (the asm: the EC
 *     version, dosreale.geo).
 */
#include "soundblaster.h"
#include <system.h>
#include <file.h>
#include <initfile.h>
#include <driver.h>
#include <string.h>

word numOfVoices;
word numOfDACs;
DriverStrategy *DMADriver;
ghal_irq_source *dmaInterrupt;

static const char refusalNotice[] = "DAC on SoundBlaster is currently active";

#define DOS_ENVIRON_BUFFER_SIZE	80

/*
 * GetDefaultSettings: the base port (A, hex), interrupt (I) and DMA
 * channel (D) from the DOS environment's BLASTER; what it does not
 * have stays (220h, 7, 1).  As the asm: the hex digits are read as
 * decimal digits ORed into the low byte, a nibble apart.
 */
static void GetDefaultSettings(void)
{
    char buf[DOS_ENVIRON_BUFFER_SIZE];
    char *p, *tok, *q, end;
    word v, *dest;
    sdword n;

    memset(buf, 0, sizeof(buf));
    if (SysGetDosEnvironment("BLASTER", buf, sizeof(buf) - 1))
	return;
    p = buf;
    for (;;) {
	while (*p == ' ' || *p == '\t')
	    p++;
	if (!*p)
	    break;
	tok = p;
	while (*p && *p != ' ' && *p != '\t')
	    p++;
	end = *p;
	*p = 0;				/* markWithNull */
	switch (tok[0]) {
	case 'A':
	case 'a': {
	    char c;

	    q = tok + 1;
	    v = 0;
	    c = *q++;
	    for (;;) {
		v = (word) (v | (byte) (c - '0'));
		c = *q++;
		if (!c)
		    break;
		v = (word) (v << 4);
	    }
	    basePortAddress = v;
	    break;
	}
	case 'D':
	case 'd':
	case 'I':
	case 'i':
	    dest = (tok[0] == 'D' || tok[0] == 'd') ? &baseDMAChannel :
		&baseInterruptLevel;
	    if (!UtilAsciiToHex32(tok + 1, &n))
		*dest = (word) n;
	    break;
	}
	if (!end)
	    break;
	p++;
    }
}

/* SBDInitChipFM: the test register (wave select on), then every
 * register as we have it; out: the voices */
static word SBDInitChipFM(void)
{
    word reg;

    SBDWriteFMReg(FMRM_TEST, 0, FMRWM_ALWAYS);
    SBDWriteFMReg(FMRM_TEST, TR_DISTORT_WAVE, FMRWM_ALWAYS);
    for (reg = FMRM_TIMER1; reg < FM_REGISTER_MAP_SIZE; reg++)
	SBDWriteFMReg((byte) reg, ourFMRegisterMap[reg], FMRWM_ALWAYS);
    return NUM_OF_VOICES;
}

/* SBDInitChipDSP: the DSP reset (it answers AAh) and its speaker on;
 * TRUE (carry) if there is none */
static Boolean SBDInitChipDSP(void)
{
    word reset = (word) (basePortAddress + SB_DSP_RESET);

    readStatusPort = (word) (basePortAddress + SB_DSP_DATA_AVAILABLE);
    readDataPort = (word) (basePortAddress + SB_DSP_DATA_READ);
    writeStatusPort = (word) (basePortAddress + SB_DSP_DATA_WRITE);
    writeDataPort = (word) (basePortAddress + SB_DSP_DATA_WRITE);
    ghal_io_out8(reset, 1);
    MicroDelay(TICKS_TO_DELAY_FOR_DSP_RESET);
    ghal_io_out8(reset, 0);
    if (SBDReadDSP(100) != DSP_RESET_OK)
	return TRUE;
    MicroDelay(TICKS_TO_DELAY_AFTER_DSP_RESET);
    SBDWriteDSP(DSP_TURN_ON_SPEAKER, 250);
    return FALSE;
}

/* SBDInitDMAInterrupt: the end of a DMA block interrupts */
static Boolean SBDInitDMAInterrupt(void)
{
    if (dmaInterrupt) {
	(void) ghal_irq_detach(dmaInterrupt);
	dmaInterrupt = NULL;
    }
    return ghal_irq_attach(GHAL_IRQ_HW(baseInterruptLevel),
			   SBDDACEndOfDMATransfer, NULL, &dmaInterrupt) !=
	GHAL_OK;
}

/* LoadDMADriver: SYSTEM\DMA's [dma] driver, else dosreal.geo */
static Boolean LoadDMADriver(void)
{
    char name[13];
    word size = 0;
    GeodeHandle gh = 0;
    GeodeLoadError err;

    FilePushDir();
    if (!FileSetCurrentPath(SP_SYSTEM, "dma")) {
	FilePopDir();
	return TRUE;
    }
    if (!InitFileReadStringBuffer("dma", "driver", name, sizeof(name),
				  &size) && size)
	gh = GeodeUseDriver(name, 0, 0, &err);
    if (!gh)
	gh = GeodeUseDriver("dosreal.geo", 0, 0, &err);
    FilePopDir();
    if (!gh)
	return TRUE;
    DMADriver = DriverStrategyOf(GeodeInfoDriver(gh));
    return FALSE;
}

/* SBDInitBoard: the DAC and the FM chip, what of them is there */
Boolean SBDInitBoard(void)
{
    numOfVoices = 0;
    numOfDACs = 0;
    GetDefaultSettings();
    InitMicroTimer();
    if (!SBDInitChipDSP() && !LoadDMADriver() && !SBDInitDMAInterrupt())
	numOfDACs = NUM_OF_DACS;
    numOfVoices = SBDInitChipFM();
    return FALSE;
}

/* SBDExitDriver: (Port32) the interrupt and the DAC's memory given
 * back */
void SBDExitDriver(void)
{
    if (dmaInterrupt) {
	(void) ghal_irq_detach(dmaInterrupt);
	dmaInterrupt = NULL;
    }
    if (dmaBuffer.ptr && !streamSegment) {
	ghal_dos_mem_free(&dmaBuffer);
	memset(&dmaBuffer, 0, sizeof(dmaBuffer));
    }
}

/* SBDSuspend: not while the DAC plays a stream */
Boolean SBDSuspend(DriverRegs *r)
{
    if (!streamSegment)
	return FALSE;
    if (r->DR_farPtr)
	memcpy(r->DR_farPtr, refusalNotice, sizeof(refusalNotice));
    return TRUE;
}

Boolean SBDUnsuspend(void)
{
    return SBDInitBoard();
}

/* the devices: SoundBoardNames of soundblasterStrategy.c */
extern const char *const soundBoardNames[];
extern const word soundNumBoards;

/* EnumerateDevice: the name in DR_dsSi; TRUE (carry) and
 * DP_INVALID_DEVICE if no device's name begins with it */
static Boolean EnumerateDevice(DriverRegs *r)
{
    const char *name = r->DR_dsSi;
    word len = 0, i, k;

    if (name)
	while (name[len])
	    len++;
    for (i = 0; i < soundNumBoards; i++) {
	const char *d = soundBoardNames[i];

	for (k = 0; k < len && d[k] == name[k]; k++)
	    ;
	if (k == len)
	    return FALSE;
    }
    r->DR_ax = (word) DP_INVALID_DEVICE;
    r->DR_di = 0;
    return TRUE;
}

/* SBDTestDevice: no telling whether it is there */
Boolean SBDTestDevice(DriverRegs *r)
{
    if (EnumerateDevice(r))
	return TRUE;
    r->DR_ax = DP_CANT_TELL;
    return FALSE;
}

Boolean SBDSetDevice(DriverRegs *r)
{
    if (EnumerateDevice(r))
	return TRUE;
    return SBDInitBoard();
}
