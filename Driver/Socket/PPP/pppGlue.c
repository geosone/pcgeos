/*
 * pppGlue.c -- what pppUtils.asm gives the PPP protocol core (PPPAllocBuffer,
 * PPPFreeBuffer, PPPGetBufferOptr, PPPFreeBlock, PPPGetPeerPasswd,
 * PPPDeliverPacket, PPPDeviceWrite, PPPDeviceClose, PPPLinkOpened,
 * PPPLinkClosed) over the PppGlueOps of pppGlue.h.  The packet buffers are
 * HugeLMem blocks as in the asm: PppPacketHeader (the MbufHeader and the
 * optr of the buffer) then PPP_HEADER_SIZE bytes of room for the frame
 * header, then the data.
 */
#include <ppp.h>
#include <heap.h>
#include <lmem.h>
#include <string.h>
#include <initfile.h>
#include "pppGlue.h"

#define HUGELMEM_ALLOC_WAIT_TIME	30

#define PPP_PACKET_HDR_SIZE	(sizeof(MbufHeader) + sizeof(optr))

static PppGlueOps ops;
static HugeLMemHandle heap;
static Boolean deviceOpen;
static word clientDomain;

extern Boolean _pascal HugeLMemReAlloc(optr chunk, word size);

void
PppGlueAttach(const PppGlueOps *o)
{
    ops = *o;
    if (!heap)
	heap = HugeLMemCreate(0, 3000, 12000);
}

void
PppGlueDetach(void)
{
    if (heap) {
	HugeLMemDestroy(heap);
	heap = 0;
    }
    memset(&ops, 0, sizeof(ops));
    deviceOpen = FALSE;
}

/* the optr is stored right behind the MbufHeader */
static optr *
OptrField(PACKET *p)
{
    return (optr *) ((byte *) p + sizeof(MbufHeader));
}

void
PppGlueSetDomain(word domain)
{
    clientDomain = domain;
}

void
PppGlueSetOptr(void *packet, optr buffer)
{
    *OptrField((PACKET *) packet) = buffer;
}

void
PppGlueDeviceOpened(void)
{
    deviceOpen = TRUE;
}

PACKET * _pascal
PPPAllocBuffer(word bufSize)
{
    optr buf;
    PACKET *p;

    if (!heap || HugeLMemAllocLock(heap, PPP_MIN_HDR_SIZE + bufSize,
				   HUGELMEM_ALLOC_WAIT_TIME, &buf))
	return NULL;
    p = (PACKET *) LMemDeref(buf);
    p->MH_domain = clientDomain;
    p->MH_dataSize = bufSize;
    p->MH_dataOffset = PPP_MIN_HDR_SIZE;
    p->MH_flags = PT_DATAGRAM;
    *OptrField(p) = buf;
    return p;
}

void _pascal
PPPFreeBuffer(PACKET *p)
{
    optr buf = *OptrField(p);

    HugeLMemUnlock(OptrToHandle(buf));
    HugeLMemFree(buf);
}

optr _pascal
PPPGetBufferOptr(PACKET *p)
{
    return *OptrField(p);
}

void _pascal
PPPFreeBlock(Handle h)
{
    if (h)
	MemFree(h);
}

/* the peer's password: the INI file, category ppp, key = the peer's name */
void _pascal
PPPGetPeerPasswd(unsigned char *peername, Handle *passwd, int *len)
{
    word size = 0;
    MemHandle mh;

    *passwd = 0;
    *len = 0;
    if (InitFileReadStringBlock("ppp", (const char *) peername, &mh, 0, &size)
	|| !mh)
	return;
    *passwd = mh;
    *len = size;
}

void _pascal
PPPDeliverPacket(PACKET *packet, int unit)
{
    word size = packet->MH_dataSize;

    if (ops.deliverPacket) {
	optr buf = *OptrField(packet);

	/* only the data goes: the buffer is cut to the header and the data */
	HugeLMemReAlloc(buf, packet->MH_dataOffset + size);
	HugeLMemUnlock(OptrToHandle(buf));
	ops.deliverPacket(ops.ctx, buf, size);
	return;
    }
    if (ops.deliver)
	ops.deliver(ops.ctx, PACKET_DATA(packet), size);
    PACKET_FREE(packet);
}

void
_pascal PPPDeviceWrite(unsigned char *data, word len)
{
    if (ops.write)
	ops.write(ops.ctx, data, (word) len);
}

/* TRUE when the device was open; closed now */
unsigned short
_pascal PPPDeviceClose(void)
{
    if (!deviceOpen)
	return FALSE;
    deviceOpen = FALSE;
    if (ops.closeDevice)
	ops.closeDevice(ops.ctx);
    return TRUE;
}

void
_pascal PPPLinkOpened(void)
{
    if (ops.linkOpened)
	ops.linkOpened(ops.ctx);
}

void
_pascal PPPLinkClosed(word error)
{
    if (ops.linkClosed)
	ops.linkClosed(ops.ctx, error);
}
