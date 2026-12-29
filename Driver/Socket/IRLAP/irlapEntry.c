/*
 * irlapEntry.c -- the driver table and the strategy of the IRLAP driver
 * (Port32/ABI.md 13ig).  Stage 1: the standard driver functions and a
 * control hook (IRLAP_CONTROL) with which a test calls the wire layer and
 * the event dispatch of the driver; the socket driver functions (irlapSocket.asm)
 * come with the stages of the state machine.
 */
#include <geos.h>
#include <stdlib.h>
#include <driver.h>
#include <geosdriver.h>
#include <Internal/socketDr.h>
#include <Internal/netutils.h>
#include <string.h>
#include <lmem.h>
#include "irlapInt.h"
#include "irlapCtl.h"
#include "irlapNative.h"

static Boolean IrlapStrategy(word function, DriverRegs *r);

/* SDPO_ADDRESS | SDPO_UNIT | SDPO_CUSTOM_UI */
SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(IrlapStrategy), 0, DRIVER_TYPE_SOCKET },
    NULL, 0x4000 | 0x0800 | SDPO_CUSTOM_UI, 0
};

static void
Control(IrlapCtl *c)
{
    switch (c->op) {
    case IRC_FCS:
	c->n[2] = IrlapCalcFcs((word) c->n[1], (const byte *) c->p[0],
			       (word) c->n[0]);
	break;
    case IRC_ENCODE:
	c->n[7] = IrlapEncodeFrame((byte *) c->p[0], (word) c->n[0],
				   (byte) c->n[1], (Boolean) c->n[2],
				   (byte) c->n[3], (byte) c->n[4],
				   (word) c->n[5], (const byte *) c->p[1],
				   (word) c->n[6]);
	break;
    case IRC_READ: {
	IrlapCondition err = IC_PORT_CLOSED;
	Boolean fail = IrlapReadFrame((IrlapStation *) c->p[0],
				      (IrlapByteSource *) c->p[1],
				      (byte *) c->p[2], (word) c->n[0],
				      (IrlapRxFrame *) c->p[3], &err);

	c->n[1] = fail;
	c->n[2] = err;
	break;
    }
    case IRC_EVENT: {
	word ev = (word) c->n[0];

	c->n[1] = (dword) (long) IrlapEventHandlerIndex(
	    (IrlapStation *) c->p[0], &ev);
	c->n[2] = ev;
	break;
    }
    case IRC_CHECK_FRAME:
	c->n[1] = IrlapCheckForInvalidFrame((byte) c->n[0]);
	break;
    case IRC_SEED:
	IrlapSeedRandom((word) c->n[0]);
	break;
    case IRC_RANDOM8:
	c->n[1] = IrlapGenerateRandom8((byte) c->n[0]);
	break;
    case IRC_RANDOM32:
	c->n[0] = IrlapGenerateRandom32();
	break;
    case IRC_CONNADDR:
	c->n[0] = IrlapGenConnAddr();
	break;
    case IRC_NEGOTIATE:
	c->n[1] = IrlapNegotiateConnectionParameters(
	    (IrlapStation *) c->p[0], (const byte *) c->p[1], (word) c->n[0]);
	break;
    case IRC_GET_PARAMS:
	c->n[0] = IrlapGetConnectionParams((IrlapStation *) c->p[0],
					   (byte *) c->p[1]);
	break;
    case IRC_DEFAULT_PARAMS:
	IrlapDefaultConnectionParams(
	    &((IrlapStation *) c->p[0])->IS_connectionParams);
	break;
    case IRC_PARAM_MASK: {
	static const word data[8] = { 64, 128, 256, 512, 1024, 2048, 64, 64 };
	static const word win[8] = { 1, 2, 3, 4, 5, 6, 7, 7 };
	byte mask;

	c->n[3] = IrlapParamValueToMask(c->n[0] ? win : data, (word) c->n[1],
					&mask);
	c->n[2] = mask;
	break;
    }
    case IRC_ST_INIT:
	IrlapInitStation((IrlapStation *) c->p[0], (const IrlapEnv *) c->p[1],
			 (dword) c->n[0]);
	break;
    case IRC_ST_LOCAL:
	IrlapPostLocal((IrlapStation *) c->p[0], (word) c->n[0], (word) c->n[1],
		       (dword) c->n[2]);
	break;
    case IRC_ST_LOCAL_DATA:
	IrlapPostLocalData((IrlapStation *) c->p[0], (word) c->n[0], (word) c->n[1],
			   (dword) c->n[2], c->p[1], (word) c->n[3]);
	break;
    case IRC_ST_FRAME:
	IrlapPostFrame((IrlapStation *) c->p[0], (byte) c->n[0], (byte) c->n[1],
		       (const byte *) c->p[1], (word) c->n[2]);
	break;
    case IRC_ST_TIMER:
	IrlapPostTimer((IrlapStation *) c->p[0], (byte) c->n[0]);
	break;
    case IRC_ST_RUN:
	c->n[0] = IrlapRunEvents((IrlapStation *) c->p[0]);
	break;
    case IRC_ST_FREE:
	IrlapFreeStation((IrlapStation *) c->p[0]);
	break;
    case IRC_PORT_CREATE:
	c->p[3] = IrlapPortCreate((const IrlapLine *) c->p[0], (dword) c->n[0],
				  (void (*)(void *, const IrlapIndication *)) c->p[1],
				  c->p[2]);
	break;
    case IRC_PORT_STATION:
	c->p[3] = IrlapPortStation((IrlapPort *) c->p[0]);
	break;
    case IRC_PORT_TICK:
	IrlapPortTick((IrlapPort *) c->p[0]);
	break;
    case IRC_PORT_DESTROY:
	IrlapPortDestroy((IrlapPort *) c->p[0]);
	break;
    case IRC_SERIAL_OPEN:
	c->n[2] = IrlapSerialOpen((IrlapLine *) c->p[0], (word) c->n[0], (word) c->n[1]);
	break;
    case IRC_HUGE_CREATE:
	c->n[0] = HugeLMemCreate(25, 100, 7000);
	break;
    case IRC_HUGE_DESTROY:
	HugeLMemDestroy((HugeLMemHandle) c->n[0]);
	break;
    case IRC_HUGE_PACKET: {
	optr o;
	MbufHeader *h;

	if (HugeLMemAllocLock((HugeLMemHandle) c->n[0],
			      (word) (c->n[1] + sizeof(SequencedHeader)), 60, &o)) {
	    c->n[2] = c->n[3] = 0;
	    break;
	}
	h = LMemDeref(o);
	memset(h, 0, sizeof(SequencedHeader));
	h->MH_dataSize = (word) c->n[1];
	h->MH_dataOffset = sizeof(SequencedHeader);
	memcpy((byte *) h + sizeof(SequencedHeader), c->p[0], c->n[1]);
	HugeLMemUnlock(OptrToHandle(o));
	c->n[2] = OptrToHandle(o);
	c->n[3] = OptrToChunk(o);
	break;
    }
    case IRC_HUGE_DGRAM: {
	optr o;
	DatagramHeader *h;
	word asize = (word) strlen((char *) c->p[1]);
	word hdr = sizeof(DatagramHeader) + 28;

	if (HugeLMemAllocLock((HugeLMemHandle) c->n[0],
			      (word) (hdr + asize + c->n[1]), 60, &o)) {
	    c->n[2] = c->n[3] = 0;
	    break;
	}
	h = LMemDeref(o);
	memset(h, 0, hdr);
	h->DH_common.MH_flags = 1;
	h->DH_common.MH_dataSize = (word) c->n[1];
	h->DH_common.MH_dataOffset = (word) (hdr + asize);
	h->DH_addrSize = (byte) asize;
	h->DH_addrOffset = (byte) hdr;
	h->DH_lport = (word) c->n[4];
	h->DH_rport = (word) c->n[5];
	memcpy((byte *) h + hdr, c->p[1], asize);
	memcpy((byte *) h + hdr + asize, c->p[0], c->n[1]);
	HugeLMemUnlock(OptrToHandle(o));
	c->n[2] = OptrToHandle(o);
	c->n[3] = OptrToChunk(o);
	break;
    }
    case IRC_HUGE_TAKE: {
	MemHandle han = (MemHandle) c->n[0];
	ChunkHandle ch = (ChunkHandle) c->n[1];
	MbufHeader *h;

	HugeLMemLock(han);
	h = LMemDeref(ConstructOptr(han, ch));
	c->n[2] = h->MH_dataSize;
	c->n[3] = h->MH_flags;
	c->n[4] = ((DatagramHeader *) h)->DH_lport;
	c->n[5] = ((DatagramHeader *) h)->DH_rport;
	c->n[6] = ((DatagramHeader *) h)->DH_addrSize;
	memcpy(c->p[0], (byte *) h + h->MH_dataOffset, h->MH_dataSize);
	HugeLMemUnlock(han);
	HugeLMemFree(ConstructOptr(han, ch));
	break;
    }
    case IRC_SERIAL_CLOSE:
	IrlapSerialClose((IrlapLine *) c->p[0]);
	break;
    case IRC_EVENT_COUNTS: {
	const byte *e = IrlapStateEventCounts((IrlapMachineState) c->n[0]);

	c->n[1] = e[0];
	c->n[2] = e[1];
	c->n[3] = IrlapHandlerTable[c->n[0] * 2];
	c->n[4] = IrlapHandlerTable[c->n[0] * 2 + 1];
	c->n[5] = IrlapEventTableSize();
	c->p[1] = (void *) IrlapStateLookupTable;
	c->p[2] = (void *) IrlapStateLocalEventTable;
	break;
    }
    }
}

static Boolean
IrlapStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case IRLAP_CONTROL:
	Control((IrlapCtl *) r->DR_farPtr);
	return FALSE;
    case DR_INIT:
    case DR_EXIT:
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    default:
	if (function >= 0x4000) {
	    return IrlapNativeStrategy(function, r);
	}
	return IrlapSocketStrategy(function, r);
    }
}
