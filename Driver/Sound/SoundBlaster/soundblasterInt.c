/*
 * soundblasterInt.c -- the board's data and the interrupt at the end of
 * a DMA block (the C port of soundblasterInt.asm).
 *
 * The DSP plays the stream a block at a time: each block's end raises
 * the board's interrupt, which starts the next block (no longer than
 * interruptTransferLength, no more than is on the stream) and gives
 * the block played back to the stream's writer.
 *
 * Port32: a GHAL_IRQ_HW handler (soundblasterInit.c attaches it); GHAL
 * sends the end of interrupt, also for a spurious IRQ 7, which the asm
 * left without one.  The writer's semaphore gets the block with
 * KSemAdd, which wakes a writer waiting on it (the asm added to its
 * value and woke the reader's queue).  The reader's pointer wraps as
 * the asm wrapped it (one byte short past SD_max: only this driver
 * reads it); the mirror the 8237 reads keeps its own position
 * (soundblasterDAC.c).
 */
#include "soundblaster.h"

/* ourFMRegisterMap: what the FM registers were last written with */
byte ourFMRegisterMap[FM_REGISTER_MAP_SIZE];

word basePortAddress = DEFAULT_BASE_ADDRESS;
word baseInterruptLevel = DEFAULT_IRQ_LEVEL;
word baseDMAChannel = DEFAULT_DMA_CHANNEL;
/* the DSP's ports: offsets, the base added by SBDInitChipDSP */
word readStatusPort = SB_DSP_DATA_AVAILABLE;
word lastInterruptTransferLength;
word readDataPort = SB_DSP_DATA_READ;
word writeStatusPort = SB_DSP_DATA_WRITE;
word writeDataPort = SB_DSP_DATA_WRITE;
byte interruptTransferMode;
word interruptTransferLength;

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

/* SBDDACEndOfDMATransfer: a block played */
void SBDDACEndOfDMATransfer(void *ctx)
{
    StreamData *sd;
    word cx, ptr;

    (void) ctx;
    if (baseInterruptLevel == 7) {
	/* SBDDACEndOfDMATransferInt7: a real IRQ 7 is in service */
	ghal_io_out8(IC1_CMDPORT, IC_READ_ISR);
	if (!(ghal_io_in8(IC1_CMDPORT) & 0x80))
	    return;			/* bumInterrupt */
    }
    /* the DSP's interrupt acknowledged */
    (void) ghal_io_in8(readStatusPort);
    dataOnStream = (word) (dataOnStream - lastInterruptTransferLength);
    if ((sword) dataOnStream <= 0) {
	/* emptyStream */
	cx = lastInterruptTransferLength;
	interruptTransferLength = 0;
	lastInterruptTransferLength = 0;
    } else {
	word ax = interruptTransferLength;

	if (ax > dataOnStream)
	    ax = dataOnStream;		/* trimTransferAmount */
	SBDDACDMANextBlock(interruptTransferMode, ax);
	cx = lastInterruptTransferLength;
	lastInterruptTransferLength = ax;
    }
    /* updateStream: the block played is the writer's again */
    if (!streamSegment)
	return;				/* detached meanwhile */
    sd = StreamDataOf(streamSegment);
    sd->SD_reader.SSD_sem.Sem_value = (sword) (sd->SD_reader.SSD_sem.Sem_value -
					       (sword) cx);
    KSemAdd(&sd->SD_writer.SSD_sem, (sword) cx);
    ptr = (word) (cx + sd->SD_reader.SSD_ptr);
    if (ptr > sd->SD_max)
	ptr = (word) (ptr - sd->SD_max + SD_DATA_OFFSET - 1);	/* modulos */
    sd->SD_reader.SSD_ptr = ptr;
    StreamWriteDataNotify(sd);
}
