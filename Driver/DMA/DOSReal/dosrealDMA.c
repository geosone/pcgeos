/*
 * dosrealDMA.c -- the DMA functions of the DOS DMA driver (the C port of
 * dosrealDMA.asm): channels requested and released, DMA requests
 * masked and unmasked, a transfer programmed and stopped, on the 8237
 * DMA controllers through ghal_io.
 *
 * As the asm (kept, with what it did odd):
 *   - the mask register of the second chip is written when the whole
 *     mask of channels is 1Fh or more (channels 5-7), not per channel;
 *   - DR_STOP_DMA_TRANSFER reads the count without clearing the flip-
 *     flop first, and doubles it (words) for channel 3 too;
 *   - DR_CHECK_TC_REACHED is not supported (EC: a fatal error).
 */
#include "dosreal.h"

byte dmaChannelUsage;
byte dmaRunningOnAt;

/* the ports of each channel */
static const byte pagePortAddress[8] = {
    CHANNEL_ZERO_PAGE, CHANNEL_ONE_PAGE, CHANNEL_TWO_PAGE,
    CHANNEL_THREE_PAGE, CHANNEL_FOUR_PAGE /* better never be used */,
    CHANNEL_FIVE_PAGE, CHANNEL_SIX_PAGE, CHANNEL_SEVEN_PAGE
};
static const byte lengthPortAddress[8] = {
    CHANNEL_ZERO_COUNT, CHANNEL_ONE_COUNT, CHANNEL_TWO_COUNT,
    CHANNEL_THREE_COUNT, CHANNEL_FOUR_COUNT,
    CHANNEL_FIVE_COUNT, CHANNEL_SIX_COUNT, CHANNEL_SEVEN_COUNT
};
static const byte addressPortAddress[8] = {
    CHANNEL_ZERO_OFFSET, CHANNEL_ONE_OFFSET, CHANNEL_TWO_OFFSET,
    CHANNEL_THREE_OFFSET, CHANNEL_FOUR_OFFSET,
    CHANNEL_FIVE_OFFSET, CHANNEL_SIX_OFFSET, CHANNEL_SEVEN_OFFSET
};
static const byte modePortAddress[8] = {
    PC_CHANNEL_MODE, PC_CHANNEL_MODE, PC_CHANNEL_MODE, PC_CHANNEL_MODE,
    AT_CHANNEL_MODE, AT_CHANNEL_MODE, AT_CHANNEL_MODE, AT_CHANNEL_MODE
};
static const byte flipFlopPortAddress[8] = {
    PC_CLEAR_FLIP_FLOP, PC_CLEAR_FLIP_FLOP, PC_CLEAR_FLIP_FLOP,
    PC_CLEAR_FLIP_FLOP, AT_CLEAR_FLIP_FLOP, AT_CLEAR_FLIP_FLOP,
    AT_CLEAR_FLIP_FLOP, AT_CLEAR_FLIP_FLOP
};

#define DL(r)	((byte) (r)->DR_dx)
#define DH(r)	((byte) ((r)->DR_dx >> 8))

/*
 * DOSRDMAWriteMaskRegisters: the single mask register written for each
 * channel of the mask (not the all-mask register: that would change
 * channels DOS or a TSR set).  setting: MRM_DISABLE or 0.
 */
static void WriteMaskRegisters(byte mask, byte setting)
{
    byte changes = mask;
    word ch;

    for (ch = 0; ch < 8; ch++, changes >>= 1) {
	if (!(changes & 1))
	    continue;
	/* 8 or 16 bit channel: as the asm, by the whole mask */
	ghal_io_out8(mask >= 0x1f ? AT_SINGLE_REQUEST_MASK :
		     PC_SINGLE_REQUEST_MASK,
		     (byte) ((ch & MRM_CHANNEL) | setting));
    }
}

/* DOSRDMARequest: dl the channels wanted; out: dl the ones not granted */
void DOSRDMARequest(DriverRegs *r)
{
    byte dl = DL(r);

    if (dmaChannelUsage & dl) {
	dl &= dmaChannelUsage;
	EC_ERROR_IF(dl == 0, -1);
    } else {
	dmaChannelUsage |= dl;
	dl = 0;
    }
    r->DR_dx = (r->DR_dx & ~0xffu) | dl;
}

/* DOSRDMARelease: dl the channels given back */
void DOSRDMARelease(DriverRegs *r)
{
    byte dl = DL(r);

    EC_ERROR_IF((dmaChannelUsage & dl) != dl, BAD_DMA_RELEASE_MASK);
    dmaChannelUsage ^= dl;
    EC_ERROR_IF(dmaChannelUsage & dl, BAD_DMA_RELEASE_MASK);
}

/* DOSRDMADisable: no DREQ to the chip for the channels of dl */
void DOSRDMADisable(DriverRegs *r)
{
    byte dl = DL(r);

    EC_ERROR_IF((dmaChannelUsage & dl) != dl, BAD_DMA_DISABLE_MASK);
    WriteMaskRegisters(dl, MRM_DISABLE);
}

/* DOSRDMAEnable: DREQ to the chip again for the channels of dl */
void DOSRDMAEnable(DriverRegs *r)
{
    byte dl = DL(r);

    EC_ERROR_IF((dmaChannelUsage & dl) != dl, BAD_DMA_ENABLE_MASK);
    WriteMaskRegisters(dl, 0);
}

/*
 * DOSRDMATransfer: the chip set up for a transfer.  bx:si the buffer
 * (word aligned for 16-bit DMA), cx its length - 1 (bytes, or words
 * on channels 5-7), dl the channel, dh the ModeRegisterMask; out: cx
 * the length programmed (less if the buffer crossed a page)
 */
void DOSRDMATransfer(DriverRegs *r)
{
    word seg = (word) r->DR_bx, cx = (word) r->DR_cx;
    byte ch = DL(r), mode = DH(r);
    word page, addr, end;

    EC_ERROR_IF(ch == 4 || ch > 7, BAD_DMA_CHANNEL);
    ch &= 7;
    /* the page (A16-A19) and address of the buffer: real-mode
     * segment:offset as the 20-bit address */
    page = (word) (seg >> 12);
    addr = (word) (seg << 4);
    end = (word) (addr + (word) r->DR_si);
    if (end < addr)
	page++;
    addr = end;
    if (ch >= 4) {
	/* the second chip counts words with the address lines shifted:
	 * a 128K range; the page register's lowest bit is not wired, an
	 * odd page goes into the address */
	addr >>= 1;
	if (page & 1)
	    addr += 0x8000;
    }
    /* the flip-flop cleared, so the low byte comes first */
    ghal_io_out8(flipFlopPortAddress[ch], 0);
    ghal_io_out8(pagePortAddress[ch], (byte) page);
    ghal_io_out8(addressPortAddress[ch], (byte) addr);
    ghal_io_out8(addressPortAddress[ch], (byte) (addr >> 8));
    end = (word) (addr + cx);
    if (end < addr)
	cx = (word) (cx - end);		/* crossed a page: up to its end */
    ghal_io_out8(lengthPortAddress[ch], (byte) cx);
    ghal_io_out8(lengthPortAddress[ch], (byte) (cx >> 8));
    ghal_io_out8(modePortAddress[ch], (byte) ((ch & 3) | mode));
    r->DR_cx = cx;
}

/* DOSRDMACheckTC: not supported (the asm: an error under EC) */
Boolean DOSRDMACheckTC(DriverRegs *r)
{
    (void) r;
    EC_ERROR(-1);
    return FALSE;
}

/* DOSRDMAStop: the channel of dl masked; out: cx the count left */
void DOSRDMAStop(DriverRegs *r)
{
    byte ch = (byte) (DL(r) & 7);
    word count;

    WriteMaskRegisters((byte) (1 << ch), MRM_DISABLE);
    count = ghal_io_in8(lengthPortAddress[ch]);
    count = (word) (count | (ghal_io_in8(lengthPortAddress[ch]) << 8));
    if (ch >= 3)			/* (the asm: "AT", channel 3 too) */
	count = (word) (count << 1);
    r->DR_cx = count;
}
