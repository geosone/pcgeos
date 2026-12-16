/*
 * tcpipUtils.c -- after tcpipUtils.asm: the C stubs of the TCP/IP driver.
 * The data buffers (HugeLMem chunks with a packet header), the checksum and
 * the byte order, the input queue.
 *
 * Differences from the asm: a data buffer is the packet's header and then
 * its data in the chunk, as there; the chunk is locked with TcpipLock
 * (HugeLMemLock) as before.  The input queue is a list in the driver's
 * state, not an LMem queue (the asm's QueueLMem...): the packets are
 * the same optrs in the same order, and the driver thread gets one message
 * when the queue turns from empty to not empty.
 */
#include "tcpipInt.h"

TcpipState Tcpip;

/* TcpipAllocDataBuffer: a data buffer with room for the link's header */
optr _pascal
TcpipAllocDataBuffer(word bufferSize, word link)
{
    LinkControlBlock *lcb;
    word reserved, clientHan;
    optr buffer;
    MbufHeader *h;

    lcb = LinkTableGetEntry(link);
    /* the IP header follows the reserved bytes: a multiple of four keeps
     * its fields aligned (the C structures are not packed) */
    reserved = (lcb->LCB_minHdr + 3) & ~3;
    clientHan = lcb->LCB_clientHan;
    LinkTableUnlock();
    if (HugeLMemAllocLock(Tcpip.hugeLMemBlock, reserved + bufferSize,
			  HUGELMEM_ALLOC_WAIT_TIME, &buffer))
	return 0;
    h = LMemDeref(buffer);
    h->MH_flags = PT_SEQUENCED;
    h->MH_dataOffset = reserved;
    h->MH_dataSize = bufferSize;
    h->MH_domain = clientHan;
    HugeLMemUnlock(OptrToHandle(buffer));
    return buffer;
}

#ifdef MERGE_TCP_SEGMENTS
/* TcpipDupDataBuffer: a copy of a data buffer (its header and data) with
 * room for extraSize more bytes of data; left locked, 0 when there is no
 * room.  The buffer is locked. */
optr _pascal
TcpipDupDataBuffer(optr buffer, word extraSize)
{
    MbufHeader *h = LMemDeref(buffer), *n;
    word size = h->MH_dataOffset + h->MH_dataSize;
    optr copy;

    if (HugeLMemAllocLock(Tcpip.hugeLMemBlock, size + extraSize, 0, &copy))
	return 0;
    n = LMemDeref(copy);
    memcpy(n, h, size);
    return copy;
}
#endif

void _pascal
TcpipFreeDataBuffer(optr buffer)
{
    HugeLMemFree(buffer);
}

void _pascal
TcpipLock(MemHandle mh)
{
    HugeLMemLock(mh);
}

void _pascal
TcpipUnlock(MemHandle mh)
{
    HugeLMemUnlock(mh);
}

/* Checksum: the 16 bit ones complement of the ones complement sum */
word _pascal
Checksum(word *buffer, word nbytes)
{
    const byte *p = (const byte *) buffer;
    dword sum = 0;
    word n = nbytes >> 1;

    while (n--) {
	sum += (word) (p[0] | (p[1] << 8));	/* in the host's order */
	p += 2;
    }
    if (nbytes & 1)
	sum += p[0];
    while (sum >> 16)
	sum = (sum & 0xffff) + (sum >> 16);
    return (word) ~sum;
}

word _pascal
NetworkToHostWord(word value)
{
    return (word) ((value >> 8) | (value << 8));
}

dword _pascal
NetworkToHostDWord(dword value)
{
    return (value >> 24) | ((value >> 8) & 0xff00) |
	((value << 8) & 0xff0000) | (value << 24);
}

/* the input queue: what TcpipReceivePacket stores for the driver thread */
typedef struct TcpipInEntry {
    struct TcpipInEntry *next;
    optr buffer;
} TcpipInEntry;

/* TcpipEnqueuePacket: TRUE when the queue was empty (the thread must be
 * told), FALSE otherwise or with no room (error: *full) */
Boolean
TcpipEnqueuePacket(optr buffer, Boolean *full)
{
    TcpipInEntry *e = Alloc(sizeof(*e));
    Boolean wasEmpty;

    *full = FALSE;
    if (!e) {
	*full = TRUE;
	return FALSE;
    }
    e->next = NULL;
    e->buffer = buffer;
    ThreadPSem(Tcpip.inLock);
    if (Tcpip.inCount >= TCPIP_MAX_INPUT_QUEUE) {
	ThreadVSem(Tcpip.inLock);
	Free(e);
	*full = TRUE;
	return FALSE;
    }
    wasEmpty = Tcpip.inHead == NULL;
    if (Tcpip.inTail)
	Tcpip.inTail->next = e;
    else
	Tcpip.inHead = e;
    Tcpip.inTail = e;
    Tcpip.inCount++;
    ThreadVSem(Tcpip.inLock);
    return wasEmpty;
}

/* TcpipDequeuePacket: the front packet; more packets in the queue: another
 * message for the driver thread to go on */
optr _pascal
TcpipDequeuePacket(void)
{
    TcpipInEntry *e;
    optr buffer;
    Boolean more;

    ThreadPSem(Tcpip.inLock);
    e = Tcpip.inHead;
    if (!e) {
	ThreadVSem(Tcpip.inLock);
	return 0;
    }
    Tcpip.inHead = e->next;
    if (!Tcpip.inHead)
	Tcpip.inTail = NULL;
    Tcpip.inCount--;
    more = Tcpip.inHead != NULL;
    ThreadVSem(Tcpip.inLock);
    buffer = e->buffer;
    Free(e);
    if (more)
	TcpipSendMsg(MSG_TCPIP_RECEIVE_DATA_ASM, 0, 0, 0, FALSE);
    return buffer;
}

/* the packets still in the queue are freed (TcpipDestroyInputQueue) */
void
TcpipDestroyInputQueue(void)
{
    TcpipInEntry *e;

    ThreadPSem(Tcpip.inLock);
    while ((e = Tcpip.inHead) != NULL) {
	Tcpip.inHead = e->next;
	HugeLMemFree(e->buffer);
	Free(e);
    }
    Tcpip.inTail = NULL;
    Tcpip.inCount = 0;
    ThreadVSem(Tcpip.inLock);
}
