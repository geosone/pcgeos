/*
 * irlapDiscovery.c -- the discovery of the IRLAP driver (irlapDiscovery.asm:
 * DiscoveryRequestNDM, RecvDiscoveryXidCmdNDM, SlotTimerExpiredQUERY,
 * DiscoveryAbortConditionQUERY, RecvDiscoveryXidRspQUERY,
 * RecvDiscoveryXidCmdREPLY, RecvTestCmdNDM, QueryTimerExpiredREPLY, the
 * timers and the XID frames; irlapActions.asm: DiscoveryIndication,
 * DiscoveryConfirm; Port32/ABI.md 13ig).
 */
#include <geos.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

/* IS_slotCount and IS_selectedSlot are the slot number of the XID frame
 * and IS_maxSlot is IS_retryN2 (equates of irlapInt.def) */
#define IS_slotCount	IS_discoveryXIDFrame.IDXF_slotNumber
#define IS_selectedSlot	IS_discoveryXIDFrame.IDXF_slotNumber
#define IS_maxSlot	IS_retryN2

static const byte slotLookupTable[4] = { 1, 6, 8, 16 };

#ifdef ERROR_CHECK
#define QUERY_TICKS_PER_SLOT	(IRLAP_DISCOVERY_SLOT_TIMEOUT * 6)
#else
#define QUERY_TICKS_PER_SLOT	(IRLAP_DISCOVERY_SLOT_TIMEOUT * 3)
#endif

/* ---- the indications ---- */

/* DiscoveryIndication: a remote's discovery (flags with DLF_REMOTE and the
 * frame received) or the end of ours (media busy, aborted) */
void
IrlapDiscoveryIndication(IrlapStation *st, word flags,
			 const IrlapDiscoveryXidFrame *frame)
{
    IrlapIndication ind;
    IrlapDiscoveryLog log;

    memset(&ind, 0, sizeof(ind));
    ind.type = NII_DISCOVERY_INDICATION;
    ind.flags = flags;
    if ((flags & (DLF_REMOTE | DLF_SNIFF)) && frame) {
	log.DL_flags = flags;
	log.DL_devAddr = frame->IDXF_srcDevAddr;
	memcpy(log.DL_info, frame->IDXF_discoveryInfo, sizeof(log.DL_info));
	ind.log = &log;
    }
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* DiscoveryConfirm: the log to the client; the time of the last receipt
 * is set back so that the line does not look busy */
void
IrlapDiscoveryConfirm(IrlapStation *st)
{
    IrlapIndication ind;

    memset(&ind, 0, sizeof(ind));
    ind.type = NII_DISCOVERY_CONFIRMATION;
    ind.block = st->IS_discoveryLogBlock;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
    st->IS_lastReceiptTime = (dword) (st->IS_env.getCount(st->IS_env.ctx) -
				      IRLAP_CHECK_BUSY_TICKS);
}

/* ---- the timers and the frames ---- */

static void
StartSlotTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_SLOT, IRLAP_DISCOVERY_SLOT_TIMEOUT);
}

static void
StopSlotTimer(IrlapStation *st)
{
    IrlapStopTimer(st, &st->IS_pTimer);
}

static void
StartQueryTimer(IrlapStation *st, word ticks)
{
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_QUERY, ticks);
}

/* the discovery info goes only with the last frame (slot 0xff) */
static void
SendDiscoveryXIDCmdFrame(IrlapStation *st)
{
    word size = sizeof(IrlapDiscoveryXidFrame);

    if (st->IS_discoveryXIDFrame.IDXF_slotNumber !=
	IRLAP_LAST_DISCOVERY_XID_SLOT) {
	size -= IRLAP_DISCOVERY_INFO_SIZE;
    }
    st->IS_extStatus |= IES_MIN_TURNAROUND;
    IrlapSendUFrame(st, (byte) (IRLAP_BROADCAST_CONNECTION_ADDR | IAF_CRBIT),
		    (byte) (IUC_XID_CMD | 0x10),
		    (const byte *) &st->IS_discoveryXIDFrame, size);
}

static void
SendDiscoveryXIDRspFrame(IrlapStation *st)
{
    st->IS_extStatus |= IES_MIN_TURNAROUND;
    IrlapSendUFrame(st, IRLAP_BROADCAST_CONNECTION_ADDR,
		    (byte) (IUR_XID_RSP | 0x10),
		    (const byte *) &st->IS_discoveryXIDFrame,
		    sizeof(IrlapDiscoveryXidFrame));
}

/* the frame of an event, zero padded (a frame without the discovery info
 * is shorter: the asm reads what follows) */
static void
FrameOf(const IrlapEvent *ev, IrlapDiscoveryXidFrame *f)
{
    memset(f, 0, sizeof(*f));
    if (ev->data) {
	memcpy(f, ev->data, ev->dataSize < sizeof(*f) ? ev->dataSize : sizeof(*f));
    }
}

/* ---- NDM ---- */

/* DiscoveryRequestNDM: cl = the number of slots (IrlapUserTimeSlot), ch =
 * the type, dxbp = the device to resolve */
static void
DiscoveryRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    IrlapDiscoveryXidFrame *f = &st->IS_discoveryXIDFrame;
    byte bl = (byte) ev->cx;
    byte slots;
    word nlogs;

    if (IrlapCheckMediaBusy(st)) {
	IrlapDiscoveryIndication(st, DLF_MEDIA_BUSY, NULL);
	return;
    }
    slots = slotLookupTable[bl & 3];
    st->IS_maxSlot = (byte) (slots - 1);
    f->IDXF_slotNumber = 0;
    f->IDXF_formatID = IXFI_DISCOVERY_XID;
    f->IDXF_srcDevAddr = st->IS_devAddr;
    f->IDXF_destDevAddr = IRLAP_BROADCAST_DEV_ADDR;
    f->IDXF_xidFlags = (byte) (bl & ~IXDF_GEN_NEW_DEV_ADDR);
    f->IDXF_version = 0;
    if ((ev->cx >> 8) == IDT_ADDRESS_RESOLUTION) {
	f->IDXF_destDevAddr = ev->dxbp;
	f->IDXF_xidFlags |= IXDF_GEN_NEW_DEV_ADDR;
    }
    SendDiscoveryXIDCmdFrame(st);
    StartSlotTimer(st);
    /* a new log: the discovery information stays for some time */
    if (st->IS_discoveryLogBlock) {
	free(st->IS_discoveryLogBlock);
    }
    nlogs = slots;
    st->IS_discoveryLogBlock = calloc(1, sizeof(IrlapDiscoveryLogBlock) +
				      nlogs * sizeof(IrlapDiscoveryLog));
    if (st->IS_discoveryLogBlock) {
	st->IS_discoveryLogBlock->DLB_maxLogs = (byte) nlogs;
    }
    IrlapChangeState(st, IMS_QUERY);
}

/* RecvDiscoveryXidCmdNDM: a remote primary's discovery frame: pick a slot,
 * answer if it is the first, wait for the end of the discovery */
void
RecvDiscoveryXidCmdNDM(IrlapStation *st, IrlapEvent *ev)
{
    IrlapDiscoveryXidFrame f;
    byte ax, cl, dl;

    FrameOf(ev, &f);
    if (f.IDXF_srcDevAddr == IRLAP_NULL_DEV_ADDR ||
	f.IDXF_srcDevAddr == IRLAP_BROADCAST_DEV_ADDR) {
	return;
    }
    if (f.IDXF_destDevAddr != st->IS_devAddr &&
	f.IDXF_destDevAddr != IRLAP_BROADCAST_DEV_ADDR) {
	return;
    }
    if (f.IDXF_formatID != IXFI_DISCOVERY_XID) {
	return;
    }
    st->IS_discoveryXIDFrame.IDXF_formatID = f.IDXF_formatID;
    st->IS_discoveryXIDFrame.IDXF_xidFlags = f.IDXF_xidFlags;
    st->IS_discoveryXIDFrame.IDXF_destDevAddr = f.IDXF_srcDevAddr;
    ax = (byte) (f.IDXF_xidFlags & IXDF_NUM_SLOTS);
    if (f.IDXF_xidFlags & IXDF_GEN_NEW_DEV_ADDR) {
	/* address resolution: a new device address */
	st->IS_devAddr = IrlapGenerateRandom32();
    }
    cl = f.IDXF_slotNumber;
    dl = slotLookupTable[ax];
    ax = dl;				/* the number of slots */
    if ((byte) (dl - 1) < cl) {
	return;				/* an invalid slot value */
    }
    dl = (byte) (dl - 1 - cl);
    dl = IrlapGenerateRandom8(dl);
    dl = (byte) (dl + cl);
    st->IS_selectedSlot = dl;
    st->IS_discoveryXIDFrame.IDXF_srcDevAddr = st->IS_devAddr;
    st->IS_status &= ~ISS_FRAME_SENT;
    if (dl == 0) {
	SendDiscoveryXIDRspFrame(st);
	st->IS_status |= ISS_FRAME_SENT;
    }
    StartQueryTimer(st, (word) (ax * QUERY_TICKS_PER_SLOT));
    IrlapChangeState(st, IMS_REPLY);
}

/* RecvTestCmdNDM: a test frame for us or for all is answered with the
 * addresses exchanged and the data the same */
static void
RecvTestCmdNDM(IrlapStation *st, IrlapEvent *ev)
{
    byte *p = ev->data;
    dword src, dest;

    if (!p || ev->dataSize < 8) {
	return;
    }
    memcpy(&src, p, 4);
    memcpy(&dest, p + 4, 4);
    if (dest != IRLAP_BROADCAST_DEV_ADDR && dest != st->IS_devAddr) {
	return;
    }
    memcpy(p + 4, &src, 4);
    memcpy(p, &st->IS_devAddr, 4);
    /* the Genoa test suite wants about 10 ms before the answer */
    if (st->IS_env.sleep) {
	st->IS_env.sleep(st->IS_env.ctx, 2);
    }
    IrlapSendUFrame(st, IRLAP_BROADCAST_CONNECTION_ADDR,
		    (byte) (IUR_TEST_RSP | 0x10), p, ev->dataSize);
}

/* ---- QUERY ---- */

/* SlotTimerExpiredQUERY: the next slot, or the end of the discovery */
static void
SlotTimerExpiredQUERY(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    if (st->IS_slotCount >= st->IS_maxSlot) {
	st->IS_slotCount = IRLAP_LAST_DISCOVERY_XID_SLOT;
	SendDiscoveryXIDCmdFrame(st);
	IrlapDiscoveryConfirm(st);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    st->IS_slotCount++;
    SendDiscoveryXIDCmdFrame(st);
    StartSlotTimer(st);
}

/* DiscoveryAbortConditionQUERY (not in the tables: "never happens") */
void
IrlapDiscoveryAbortConditionQUERY(IrlapStation *st)
{
    StopSlotTimer(st);
    st->IS_slotCount = IRLAP_LAST_DISCOVERY_XID_SLOT;
    SendDiscoveryXIDCmdFrame(st);
    IrlapDiscoveryIndication(st, DLF_ABORTED, NULL);
}

/* RecvDiscoveryXidRspQUERY: the answer goes into the log */
static void
RecvDiscoveryXidRspQUERY(IrlapStation *st, IrlapEvent *ev)
{
    IrlapDiscoveryXidFrame f;
    IrlapDiscoveryLogBlock *b = st->IS_discoveryLogBlock;
    IrlapDiscoveryLog *l;

    FrameOf(ev, &f);
    if (f.IDXF_srcDevAddr == IRLAP_NULL_DEV_ADDR ||
	f.IDXF_srcDevAddr == IRLAP_BROADCAST_DEV_ADDR ||
	f.IDXF_formatID != IXFI_DISCOVERY_XID) {
	return;
    }
    /* (the asm would write behind a block that has too many answers) */
    if (!b || b->DLB_lastIndex >= b->DLB_maxLogs) {
	return;
    }
    l = &b->DLB_log[b->DLB_lastIndex];
    l->DL_flags = (word) ((((word) ev->dataSize -
			    (word) offsetof(IrlapDiscoveryXidFrame,
					    IDXF_discoveryInfo)) <<
			   DLF_INFO_SIZE_SHIFT) |
			  DLF_VALID | DLF_SOLICITED | DLF_REMOTE);
    l->DL_devAddr = f.IDXF_srcDevAddr;
    memcpy(l->DL_info, f.IDXF_discoveryInfo, sizeof(l->DL_info));
    b->DLB_lastIndex++;
    b->DLB_flags |= DBF_LOG_RCVD;
}

/* ---- REPLY ---- */

static void
QueryTimerExpiredREPLY(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_NDM);
}

/* RecvDiscoveryXidCmdREPLY: the next slot's frame: answer if we have not and
 * the slot is ours or past; the end frame ends the discovery */
static void
RecvDiscoveryXidCmdREPLY(IrlapStation *st, IrlapEvent *ev)
{
    IrlapDiscoveryXidFrame f, *mine = &st->IS_discoveryXIDFrame;

    FrameOf(ev, &f);
    if (f.IDXF_destDevAddr == IRLAP_NULL_DEV_ADDR ||
	f.IDXF_srcDevAddr == IRLAP_BROADCAST_DEV_ADDR ||
	f.IDXF_formatID != IXFI_DISCOVERY_XID) {
	return;
    }
    if (f.IDXF_slotNumber == IRLAP_LAST_DISCOVERY_XID_SLOT) {
	IrlapStopTimer(st, &st->IS_pTimer);
	IrlapDiscoveryIndication(st, DLF_VALID | DLF_REMOTE, &f);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    if ((st->IS_status & ISS_FRAME_SENT) ||
	f.IDXF_slotNumber < st->IS_selectedSlot) {
	return;
    }
    mine->IDXF_formatID = 1;
    mine->IDXF_version = 0;
    mine->IDXF_srcDevAddr = st->IS_devAddr;
    mine->IDXF_destDevAddr = f.IDXF_srcDevAddr;
    mine->IDXF_xidFlags = f.IDXF_xidFlags;
    SendDiscoveryXIDRspFrame(st);
    st->IS_status |= ISS_FRAME_SENT;
}

void
IrlapRegisterDiscovery(void)
{
    IrlapRegisterAction("DiscoveryRequestNDM", DiscoveryRequestNDM);
    IrlapRegisterAction("RecvDiscoveryXidCmdNDM", RecvDiscoveryXidCmdNDM);
    IrlapRegisterAction("RecvTestCmdNDM", RecvTestCmdNDM);
    IrlapRegisterAction("SlotTimerExpiredQUERY", SlotTimerExpiredQUERY);
    IrlapRegisterAction("RecvDiscoveryXidRspQUERY", RecvDiscoveryXidRspQUERY);
    IrlapRegisterAction("QueryTimerExpiredREPLY", QueryTimerExpiredREPLY);
    IrlapRegisterAction("RecvDiscoveryXidCmdREPLY", RecvDiscoveryXidCmdREPLY);
}
