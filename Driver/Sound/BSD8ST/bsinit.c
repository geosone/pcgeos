/*
 * bsinit.c -- the board set up (the C port of bsinit.asm): its settings
 * from BLASTER (A, I, D) and the [sound] section of the ini file
 * (Address, Irq, Dma), the DSP reset and its version, the DMA driver
 * loaded, the DAC's interrupt hooked, the FM chip initialized; exit,
 * suspend and the device functions.
 *
 * Port32:
 *   - the interrupt is a GHAL_IRQ_HW handler, attached once (the asm
 *     hooked the vector again at each initialization, unmasking the
 *     line by hand) and detached at DR_EXIT with the secondary buffer
 *     freed;
 *   - the DSP's ports are the base plus their offsets at each
 *     initialization: the asm added the base to them again at every one
 *     (DRE_SET_DEVICE, DR_UNSUSPEND after DR_INIT), which moved them off
 *     the board, except while the DSP was in its high speed mode;
 *   - DR_SUSPEND's refusal goes to DR_farPtr (the asm: cx:dx);
 *   - the DMA driver is dosreal.geo in EC builds too (the asm: the EC
 *     version, dosreale.geo);
 *   - a DMA driver that cannot be loaded, or an interrupt that cannot
 *     be attached, leave the board without its DAC (the asm counted it
 *     and went on);
 *   - the DSP is made to raise an interrupt once after its reset
 *     (DSP_FORCE_INTERRUPT, an undocumented command that boards with
 *     a Sound Blaster compatible chip, e.g. the Yamaha OPL3-SA, need
 *     before they send one after a DMA transfer); the interrupt is
 *     taken as soon as the handler is attached.
 */
#include "bsd8st.h"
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

/* the hex digits as the asm read them: each character less '0' ORed into
 * the low byte, a nibble apart */
static word HexAsciiToHex(const char *s)
{
    word v = 0;
    char c = *s++;

    for (;;) {
	v = (word) (v | (byte) (c - '0'));
	c = *s++;
	if (!c)
	    break;
	v = (word) (v << 4);
    }
    return v;
}

/*
 * GetDefaultSettings: the base port (A, hex), interrupt (I), DMA
 * channel (D) and high DMA channel (H) from the DOS environment's
 * BLASTER; what it does not have stays (220h, 5, 1).
 */
static void GetDefaultSettings(void)
{
    char buf[DOS_ENVIRON_BUFFER_SIZE];
    char *p, *tok, end;
    word *dest;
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
	case 'a':
	    basePortAddress = HexAsciiToHex(tok + 1);
	    break;
	case 'D':
	case 'd':
	case 'I':
	case 'i':
	    if (tok[0] == 'D' || tok[0] == 'd')
		dest = &baseDMAChannel;
	    else
		dest = &baseInterruptLevel;
	    if (!UtilAsciiToHex32(tok + 1, &n))
		*dest = (word) n;
	    break;
	}
	if (!end)
	    break;
	p++;
    }
}

/*
 * ReadIniFileSettings: [sound] Address (hex), Irq, Dma over what the
 * environment had; a value that is not there or 0 changes nothing, the
 * DMA channel only if 0-3.
 */
static void ReadIniFileSettings(void)
{
    char buf[20];
    word size = 0, irq = 0, dma = 4, v;
    word address = 0;

    memset(buf, 0, sizeof(buf));
    if (!InitFileReadStringBuffer("sound", "Address", buf, sizeof(buf),
				  &size) && buf[0])
	address = HexAsciiToHex(buf);
    if (!InitFileReadInteger("sound", "Irq", &v))
	irq = v;
    if (!InitFileReadInteger("sound", "Dma", &v))
	dma = v;
    if (address)
	basePortAddress = address;
    if (irq)
	baseInterruptLevel = irq;
    if (dma <= 3)
	baseDMAChannel = dma;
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
 * TRUE (carry) if there is none.  Called again by the interrupt to take
 * the DSP out of its high speed mode (bswav.c). */
Boolean SBDInitChipDSP(void)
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
    SBDWriteDSP(DSP_FORCE_INTERRUPT, 0);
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

    if (DMADriver)
	return FALSE;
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
    ReadIniFileSettings();
    InitMicroTimer();
    if (!SBDInitChipDSP()) {
	BSGetDSPVersion();
	if (!LoadDMADriver() && !SBDInitDMAInterrupt())
	    numOfDACs = NUM_OF_DACS;
    }
    numOfVoices = SBDInitChipFM();
    return FALSE;
}

/* SBDExitDriver: (Port32) the interrupt and the buffer given back */
void SBDExitDriver(void)
{
    if (dmaInterrupt) {
	(void) ghal_irq_detach(dmaInterrupt);
	dmaInterrupt = NULL;
    }
    if (secBuf.ptr && !streamSegment) {
	ghal_dos_mem_free(&secBuf);
	memset(&secBuf, 0, sizeof(secBuf));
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

/* the devices: soundBoardNames of bsstrate.c */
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
