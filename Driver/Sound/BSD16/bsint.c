/*
 * bsint.c -- the FM chip's register map and the interrupt of the board
 * (the C port of bsint.asm).
 *
 * The board interrupts when a block of the DAC, of recording or of
 * NewWave play is done (auto-initialized DMA: every half of the
 * secondary buffer); what that means depends on bsStatus: recording
 * (BSRECISR), NewWave play (BSNWISR) or the DAC of the sound library
 * (BSDACISR).
 *
 * Port32: a GHAL_IRQ_HW handler (bsinit.c attaches it); GHAL sends the
 * end of interrupt, also for a spurious IRQ 7, which the asm left
 * without one, and the asm's own stack (BSCreateStack) is not needed.
 */
#include "bsd16.h"

/* ourFMRegisterMap: what the FM registers were last written with */
byte ourFMRegisterMap[FM_REGISTER_MAP_SIZE];

/*
 * ourValidFMRegisterMap: the registers the chip has (FMRegisterMap
 * without its gaps): the test, timer and keyboard split registers, the
 * 18 operator cells (OperatorCellMap: 6 of each 8, three times) of
 * each property, the 9 channels' frequency, block and feedback, the
 * drums
 */
Boolean SBDValidFMRegister(byte reg)
{
    byte off;

    if (reg < 0x20)
	return (reg >= FMRM_TEST && reg <= FMRM_CONTROL) ||
	    reg == FMRM_KEYSPLIT;
    if (reg < FMRM_FREQ || reg >= FMRM_WAVEFORM) {
	off = (byte) (reg & 0x1f);
	return off < 0x16 && (off & 7) < 6;
    }
    if (reg == FMRM_DRUMS)
	return TRUE;
    off = (byte) (reg & 0x0f);
    return (reg & 0xf0) != 0xd0 && off < 9;
}

/* SBDDACEndOfDMATransfer: a block done */
void SBDDACEndOfDMATransfer(void *ctx)
{
    (void) ctx;
    if (baseInterruptLevel == 7) {
	/* SBDDACEndOfDMATransferInt7: a real IRQ 7 is in service */
	ghal_io_out8(IC1_CMDPORT, IC_READ_ISR);
	if (!(ghal_io_in8(IC1_CMDPORT) & 0x80))
	    return;			/* bumInterrupt */
    }
    /* the DSP's interrupt acknowledged: the 16-bit DMA's own port for
     * 16 bits */
    (void) ghal_io_in8((word) (bsRecBits == 16 ? readStatusPort + 1 :
			       readStatusPort));
    if (bsStatus == BSREC_STATE_RUN)
	BSRECISR();
    else if (bsStatus == BSNW_PLAY_RUN)
	BSNWISR();
    else
	BSDACISR();
}
