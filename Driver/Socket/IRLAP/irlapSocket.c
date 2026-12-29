/*
 * irlapSocket.c -- the socket library side of the IRLAP driver
 * (irlap.asm: IrlapSocketRegister ... IrlapSocketResolveAddr; irlapSocket.asm:
 * the indication handler of a socket client, IrlapFragmentAndSend,
 * IrlapReassemblePacket, IrlapSocketDoDiscovery, ResolveConnectionAddress;
 * Port32/ABI.md 13ig stage 11).  The socket client is a native client with
 * the socket flag; its indications come on the client's thread.  One client
 * (IRLAP_MAX_NUM_CLIENTS is 1).
 *
 * Not ported yet: datagrams (DR_SOCKET_SEND_DATAGRAM, the unit data
 * indication), the duplicate device address check of the discovery, the
 * medium notifications, the message boxes (they become warnings), the
 * address dialog (IrlapAddressDialog is a hook, see below); the address
 * controller is irlapAddrCtrl.goc.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <ec.h>
#include <geode.h>
#include <heap.h>
#include <lmem.h>
#include <sem.h>
#include <thread.h>
#include <timer.h>
#include <initfile.h>
#include <geosdriver.h>
#include <Internal/socketDr.h>
#include <Internal/netutils.h>
#include "irlapInt.h"
#include "irlapNative.h"

#define IRLAP_HUGELMEM_WAIT	(4 * 60)
#define IRLAP_CONN_FAILURE_THRESHOLD	2
#define IRLAP_DISCOVERY_FAILURE_THRESHOLD	2
#define IRLAP_CURRENT_LINK_ADDR	"CURRENT"	/* IRLAP_CURRENT_LINK_ADDR */
#define IRLAP_CURRENT_ADDR_LEN	7
#define IRLAP_INDEFINITE_ADDR_CHAR	'?'
#define IRLAP_SOCKET_ADDRESS_NOT_SELECTED	(-1)
#define IUTS_6_SLOT		1

typedef struct {
    optr	packet;		/* 0 = none */
    word	bound, cur;	/* the end of the buffer, the next byte */
} Assembly;

#define PT_FIRST_FRAGMENT	0x80	/* a flag of Reassemble */
#define IRLAP_DATAGRAM_SIG1	0x6964	/* "id" */
#define IRLAP_DATAGRAM_SIG2	0x7367	/* "sg" */

/* IrlapDatagramInfo: behind the DatagramHeader of a datagram packet */
#pragma pack(push, 1)
typedef struct {
    word	IDI_sig1, IDI_sig2;
    word	IDI_dataOffset;	/* from the info to the data */
    byte	IDI_addrSize;
    byte	IDI_addrOffset;	/* from the info to the address */
    word	IDI_localPort, IDI_remotePort;
    byte	IDI_userAddr[IRLAP_ADDRESS_LEN];
} IrlapDatagramInfo;
#pragma pack(pop)

typedef struct {
    Boolean		used;
    word		native;			/* the native client handle */
    word		domain;
    SocketClientStrategy *strat;
    SemaphoreHandle	connectSem, discoverySem, mutex;
    HugeLMemHandle	huge;
    Assembly		seq, dgram;		/* the packets in reassembly */
    byte		alias[2][IRLAP_ADDRESS_LEN];	/* IS_addressAlias: key, value */
    Boolean		hasAlias;
    word		chosen;			/* index of the remote in the log */
    Boolean		timedOut;
    byte		failures;
} Sock;

static Sock sock;

/* the hook of the address controller / dialog: gets the discovery log, the
 * address the user gave; returns the index of the device or -1.  NULL: the
 * dialog is not there (nothing selected). */
word (*IrlapAddressDialog)(const IrlapDiscoveryLogBlock *log, word count,
			   const byte *userAddr);

static void
Notify(word op, DriverRegs *r)
{
    if (sock.strat) {
	sock.strat(op, r);
    }
}

static SemaphoreHandle
NewSem(word v)
{
    SemaphoreHandle s = ThreadAllocSem(v);

    HandleModifyOwner(s, GeodeGetCodeProcessHandle());
    return s;
}

static void
LinkClosed(word cond)
{
    DriverRegs r;

    (void) cond;
    memset(&r, 0, sizeof(r));
    r.DR_ax = sock.native;
    r.DR_bx = sock.domain;
    r.DR_cx = SCT_FULL;
    Notify(SCO_LINK_CLOSED, &r);
}

/* IrlapSocketReconnect: a connect request to the old destination */
static void
Reconnect(IrlapStation *st)
{
    IrlapQos q;
    DriverRegs r;

    if (st->IS_status & ISS_IRLAP_CONNECT_PROGRESS) {
	return;
    }
    st->IS_status |= ISS_IRLAP_CONNECT_PROGRESS;
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = st->IS_destDevAddr;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    memset(&r, 0, sizeof(r));
    r.DR_bx = sock.native;
    r.DR_ax = 0;
    r.DR_dsSi = &q;
    IrlapNativeStrategy(NIR_CONNECT_REQUEST, &r);
}

/* IrlapReassemblePacket: a fragment is seqInfo (the bytes still to come
 * including this fragment's) and the data; the packet of a datagram is made
 * with the same room in front as one of a connection (DatagramHeader).
 * Returns TRUE (error) if out of sequence, *done = the packet is complete */
static Boolean
Reassemble(Assembly *a, const IrlapIndication *ind, byte flags, Boolean *done)
{
    word size = (word) (ind->dataSize - 2);
    const byte *frag = ind->data + 2;
    word seq = ind->seqInfo;
    byte *p;

    *done = FALSE;
    if (flags & PT_FIRST_FRAGMENT) {
	if (a->packet) {
	    HugeLMemFree(a->packet);	/* one in reassembly is dropped */
	    a->packet = 0;
	}
	if (HugeLMemAllocLock(sock.huge, (word) (seq + sizeof(DatagramHeader)),
			      IRLAP_HUGELMEM_WAIT, &a->packet)) {
	    a->packet = 0;
	    return TRUE;
	}
	p = LMemDeref(a->packet);
	memset(p, 0, sizeof(DatagramHeader));
	((MbufHeader *) p)->MH_dataSize = seq;
	((MbufHeader *) p)->MH_dataOffset = sizeof(DatagramHeader);
	((MbufHeader *) p)->MH_flags = PT_SEQUENCED;
	((MbufHeader *) p)->MH_domain = sock.domain;
	((SequencedHeader *) p)->SH_link = sock.native;
	a->cur = sizeof(DatagramHeader);
	a->bound = (word) (seq + sizeof(DatagramHeader));
    } else {
	if (!a->packet || size > seq || a->cur + seq != a->bound) {
	    return TRUE;
	}
	HugeLMemLock(OptrToHandle(a->packet));
	p = LMemDeref(a->packet);
    }
    memcpy(p + a->cur, frag, size);
    a->cur = (word) (a->cur + size);
    HugeLMemUnlock(OptrToHandle(a->packet));
    *done = (size == seq);
    return FALSE;
}

static void
DataIndication(const IrlapIndication *ind)
{
    Boolean done;
    DriverRegs r;
    optr pkt;
    Assembly *a = &sock.seq;

    if (ind->dataSize < 2) {
	return;
    }
    /* a first fragment is the one that starts when nothing is in reassembly */
    if (Reassemble(a, ind, a->packet ? 0 : PT_FIRST_FRAGMENT, &done)) {
	return;			/* out of sequence: dropped */
    }
    if (!done) {
	return;
    }
    pkt = a->packet;
    a->packet = 0;
    memset(&r, 0, sizeof(r));
    r.DR_cx = OptrToHandle(pkt);
    r.DR_dx = OptrToChunk(pkt);
    Notify(SCO_RECEIVE_PACKET, &r);
}

/*
 * UnitdataIndication: the datagrams.  The first fragment is the one with the
 * signature behind the seqInfo.  The complete packet is [DatagramHeader]
 * [IrlapDatagramInfo][address and data]; it is passed up (as a datagram
 * packet with the ports as the sender gave them) if the address is ours.
 */
static void
UnitdataIndication(IrlapStation *st, const IrlapIndication *ind)
{
    Assembly *a = &sock.dgram;
    Boolean done, first;
    DriverRegs r;
    optr pkt;
    byte *p;
    IrlapDatagramInfo *info;
    DatagramHeader *h;
    word dataOffset;

    if (ind->dataSize < 2) {
	return;
    }
    first = ind->dataSize >= 2 + 4 &&
	(ind->data[2] | (ind->data[3] << 8)) == IRLAP_DATAGRAM_SIG1 &&
	(ind->data[4] | (ind->data[5] << 8)) == IRLAP_DATAGRAM_SIG2;
    if (Reassemble(a, ind, first ? PT_FIRST_FRAGMENT : 0, &done)) {
	return;
    }
    if (!done) {
	return;
    }
    pkt = a->packet;
    a->packet = 0;
    HugeLMemLock(OptrToHandle(pkt));
    p = LMemDeref(pkt);
    h = (DatagramHeader *) p;
    info = (IrlapDatagramInfo *) (p + sizeof(DatagramHeader));
    if (h->DH_common.MH_dataSize < sizeof(IrlapDatagramInfo) ||
	strncmp((char *) p + sizeof(DatagramHeader) + info->IDI_addrOffset,
		(char *) st->IS_discoveryXIDFrame.IDXF_discoveryInfo,
		info->IDI_addrSize > IRLAP_ADDRESS_LEN ? IRLAP_ADDRESS_LEN :
		info->IDI_addrSize) != 0 ||
	info->IDI_addrSize != strlen((char *) st->IS_discoveryXIDFrame.IDXF_discoveryInfo)) {
	/* misdelivered */
	HugeLMemUnlock(OptrToHandle(pkt));
	HugeLMemFree(pkt);
	return;
    }
    dataOffset = info->IDI_dataOffset;
    h->DH_addrSize = info->IDI_addrSize;
    h->DH_addrOffset = (byte) (info->IDI_addrOffset + sizeof(DatagramHeader));
    h->DH_lport = info->IDI_localPort;
    h->DH_rport = info->IDI_remotePort;
    h->DH_common.MH_dataSize = (word) (h->DH_common.MH_dataSize - dataOffset);
    h->DH_common.MH_dataOffset = (word) (h->DH_common.MH_dataOffset + dataOffset);
    h->DH_common.MH_flags = PT_DATAGRAM;
    HugeLMemUnlock(OptrToHandle(pkt));
    memset(&r, 0, sizeof(r));
    r.DR_cx = OptrToHandle(pkt);
    r.DR_dx = OptrToChunk(pkt);
    Notify(SCO_RECEIVE_PACKET, &r);
}

/* the indications of the station to the socket library */
static void
SocketIndication(void *ctx, word client, const IrlapIndication *ind)
{
    IrlapStation *st = IrlapNativeStation(client);
    DriverRegs r;

    (void) ctx;
    if (!st) {
	return;
    }
    switch (ind->type) {
    case NII_DISCOVERY_CONFIRMATION:
	ThreadVSem(sock.discoverySem);
	break;
    case NII_CONNECT_INDICATION: {
	IrlapQos q;

	st->IS_connFailureCount = 0;
	st->IS_status |= ISS_IRLAP_CONNECT_PROGRESS;
	if ((st->IS_status & ISS_SOCKET_LINK_OPEN) &&
	    (ind->connFlags & ICF_SOCKET_INIT)) {
	    /* a new initial connection over an open link: the old one is over */
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = client;
	    r.DR_bx = sock.domain;
	    r.DR_cx = SCT_FULL;
	    Notify(SCO_LINK_CLOSED, &r);
	}
	st->IS_status |= ISS_SOCKET_LINK_OPEN;
	memset(&r, 0, sizeof(r));
	r.DR_ax = client;
	r.DR_bx = sock.domain;
	r.DR_cx = IRLAP_ADDRESS_LEN;
	r.DR_dsSi = (void *) ind->userAddr;
	Notify(SCO_LINK_OPENED, &r);
	/* accept the connection */
	memset(&q, 0, sizeof(q));
	q.QOS_flags = QOSF_DEFAULT_PARAMS;
	memset(&r, 0, sizeof(r));
	r.DR_bx = client;
	r.DR_dsSi = &q;
	IrlapNativeStrategy(NIR_CONNECT_RESPONSE, &r);
	break;
    }
    case NII_CONNECT_CONFIRMATION:
	ThreadVSem(sock.connectSem);
	st->IS_connFailureCount = 0;
	break;
    case NII_DATA_INDICATION:
	DataIndication(ind);
	break;
    case NII_UNITDATA_INDICATION:
	UnitdataIndication(st, ind);
	break;
    case NII_RESET_INDICATION:
	memset(&r, 0, sizeof(r));
	r.DR_bx = client;
	IrlapNativeStrategy(NIR_RESET_RESPONSE, &r);
	break;
    case NII_DISCONNECT_INDICATION: {
	word cond = ind->condition;
	Boolean closed = FALSE;

	st->IS_status &= ~ISS_IRLAP_CONNECT_PROGRESS;
	if (cond == IC_CONNECTION_TIMEOUT_P || cond == IC_CONNECTION_TIMEOUT_S) {
	    /* the link is kept: send the unacked data again, reconnect */
	    word i;

	    for (i = ind->nUnacked; i > 0; i--) {
		const IrlapUnackedFrame *u = &ind->unacked[i - 1];

		memset(&r, 0, sizeof(r));
		r.DR_bx = client;
		r.DR_cx = u->size;
		r.DR_si = u->seqInfo;
		r.DR_dsSi = (void *) u->data;
		IrlapNativeStrategy(NIR_DATA_REQUEST | NIR_URGENT_MASK, &r);
	    }
	    if ((ind->nUnacked && cond == IC_CONNECTION_TIMEOUT_P) ||
		(!ind->nUnacked && st->IS_pendingConnectedData)) {
		Reconnect(st);
	    }
	    return;
	}
	if (cond == IC_CONNECTION_FAILURE) {
	    if (++st->IS_connFailureCount <= IRLAP_CONN_FAILURE_THRESHOLD) {
		Reconnect(st);
		return;
	    }
	    closed = TRUE;
	} else {
	    /* media busy, primary conflict, remote disconnection */
	    closed = TRUE;
	}
	if (closed && !sock.timedOut) {
	    LinkClosed(cond);
	    st->IS_status &= ~ISS_SOCKET_LINK_OPEN;
	}
	st->IS_sleepTime = IRLAP_SLEEP_TIMEOUT_TICKS;
	break;
    }
    default:
	break;
    }
}

/* IrlapSocketDoDiscovery: the number of logs found */
static word
DoDiscovery(IrlapStation *st)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_bx = sock.native;
    r.DR_cx = (IDT_DISCOVERY << 8) | IUTS_6_SLOT;
    IrlapNativeStrategy(NIR_DISCOVERY_REQUEST, &r);
    ThreadPSem(sock.discoverySem);
    if (!st->IS_discoveryLogBlock ||
	!(st->IS_discoveryLogBlock->DLB_flags & DBF_LOG_RCVD)) {
	return 0;
    }
    return (word) (st->IS_discoveryLogBlock->DLB_lastIndex);
}

/* the address controller (irlapAddrCtrl.goc): is there a socket client */
Boolean
IrlapSocketHasClient(void)
{
    return sock.used && IrlapNativeStation(sock.native) != NULL;
}

/* the address controller: a discovery; the names of the devices found, one
 * after the other of IRLAP_ADDRESS_LEN + 1 bytes, in a new block (the caller
 * frees it); the number of them (0: none, no block) */
word
IrlapSocketCtrlDiscovery(MemHandle *names)
{
    IrlapStation *st = IrlapNativeStation(sock.native);
    word count, i;
    byte *p;

    *names = 0;
    if (!sock.used || !st) {
	return 0;
    }
    count = DoDiscovery(st);
    if (!count) {
	return 0;
    }
    *names = MemAlloc(count * (IRLAP_ADDRESS_LEN + 1), HF_SWAPABLE,
		      HAF_STANDARD_NO_ERR);
    p = MemLock(*names);
    for (i = 0; i < count; i++) {
	memset(p, 0, IRLAP_ADDRESS_LEN + 1);
	memcpy(p, st->IS_discoveryLogBlock->DLB_log[i].DL_info,
	       IRLAP_ADDRESS_LEN);
	p += IRLAP_ADDRESS_LEN + 1;
    }
    MemUnlock(*names);
    return count;
}

/* ResolveConnectionAddress: the device address of the string */
static Boolean
ResolveAddress(IrlapStation *st, word count, const byte *addr, dword *dev)
{
    IrlapDiscoveryLogBlock *b = st->IS_discoveryLogBlock;
    word i, sel;

    if (count == 1 && memcmp(addr, IRLAP_CURRENT_LINK_ADDR,
			     IRLAP_CURRENT_ADDR_LEN) == 0) {
	*dev = (st->IS_status & ISS_SOCKET_LINK_OPEN) ? st->IS_destDevAddr :
	    b->DLB_log[0].DL_devAddr;
	sock.chosen = 0;
	return FALSE;
    }
    if (count && addr[0] != IRLAP_INDEFINITE_ADDR_CHAR) {
	for (i = 0; i < count; i++) {
	    if (strncmp((const char *) addr, (const char *) b->DLB_log[i].DL_info,
			IRLAP_ADDRESS_LEN) == 0) {
		*dev = b->DLB_log[i].DL_devAddr;
		sock.chosen = i;
		return FALSE;
	    }
	}
    }
    if (!IrlapAddressDialog) {
	return TRUE;
    }
    sel = IrlapAddressDialog(b, count, addr);
    if (sel == (word) IRLAP_SOCKET_ADDRESS_NOT_SELECTED || sel >= count) {
	return TRUE;
    }
    *dev = b->DLB_log[sel].DL_devAddr;
    sock.chosen = sel;
    return FALSE;
}

/* ResolveDatagramAddress: addr is the address string (16 bytes and a null);
 * FALSE when the datagram can go (to the address the call leaves in it) */
static Boolean
ResolveDatagramAddress(IrlapStation *st, byte *addr)
{
    IrlapDiscoveryLogBlock *b;
    word i, count, sel;

    if (memcmp(addr, IRLAP_CURRENT_LINK_ADDR, IRLAP_CURRENT_ADDR_LEN) == 0) {
	return FALSE;			/* broadcast */
    }
    if (st->IS_state == IMS_NDM && !st->IS_discoveryLogBlock) {
	DoDiscovery(st);
    }
    b = st->IS_discoveryLogBlock;
    if (addr[0] != IRLAP_INDEFINITE_ADDR_CHAR) {
	if (!b) {
	    return FALSE;		/* to the address the user gave */
	}
	count = (b->DLB_flags & DBF_LOG_RCVD) ? b->DLB_lastIndex : 0;
	for (i = 0; i < count; i++) {
	    if (strncmp((const char *) addr, (const char *) b->DLB_log[i].DL_info,
			IRLAP_ADDRESS_LEN) == 0) {
		return FALSE;
	    }
	}
	if (sock.hasAlias &&
	    strncmp((const char *) addr, (const char *) sock.alias[0],
		    IRLAP_ADDRESS_LEN) == 0) {
	    memcpy(addr, sock.alias[1], IRLAP_ADDRESS_LEN);
	    addr[IRLAP_ADDRESS_LEN] = 0;
	    return FALSE;
	}
    }
    count = (b && (b->DLB_flags & DBF_LOG_RCVD)) ? b->DLB_lastIndex : 0;
    if (!IrlapAddressDialog || !b) {
	return TRUE;
    }
    sel = IrlapAddressDialog(b, count, addr);
    if (sel == (word) IRLAP_SOCKET_ADDRESS_NOT_SELECTED || sel >= count) {
	return TRUE;
    }
    /* the alias: what the user gave stands for the device chosen */
    memcpy(sock.alias[0], addr, IRLAP_ADDRESS_LEN);
    memcpy(sock.alias[1], b->DLB_log[sel].DL_info, IRLAP_ADDRESS_LEN);
    sock.hasAlias = TRUE;
    memcpy(addr, b->DLB_log[sel].DL_info, IRLAP_ADDRESS_LEN);
    addr[IRLAP_ADDRESS_LEN] = 0;
    return FALSE;
}

/* DR_SOCKET_SEND_DATAGRAM: the packet is [DatagramHeader][...][address]
 * [data]; what goes out is the IrlapDatagramInfo (the ports crossed, the
 * address, the offsets from the info) and the data, as UI frames of the
 * negotiated size with the bytes left as seqInfo.  The packet is freed. */
static Boolean
SendDatagram(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation((word) r->DR_bx);
    MemHandle han = (MemHandle) r->DR_dx;
    ChunkHandle ch = (ChunkHandle) r->DR_bp;
    DatagramHeader *h;
    byte addr[IRLAP_ADDRESS_LEN + 1];
    byte *out;
    IrlapDatagramInfo *info;
    word size, total, left, off, n, asize;
    int tries;
    DriverRegs d;
    Boolean fail = FALSE;

    if (!st) {
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    HugeLMemLock(han);
    h = LMemDeref(ConstructOptr(han, ch));
    asize = h->DH_addrSize > IRLAP_ADDRESS_LEN ? IRLAP_ADDRESS_LEN : h->DH_addrSize;
    memset(addr, 0, sizeof(addr));
    memcpy(addr, (byte *) h + h->DH_addrOffset, asize);
    size = h->DH_common.MH_dataSize;
    total = (word) (sizeof(IrlapDatagramInfo) + size);
    out = malloc(total);
    if (!out) {
	HugeLMemUnlock(han);
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    info = (IrlapDatagramInfo *) out;
    memset(info, 0, sizeof(*info));
    info->IDI_sig1 = IRLAP_DATAGRAM_SIG1;
    info->IDI_sig2 = IRLAP_DATAGRAM_SIG2;
    info->IDI_dataOffset = sizeof(IrlapDatagramInfo);
    info->IDI_localPort = h->DH_rport;
    info->IDI_remotePort = h->DH_lport;
    memcpy(out + sizeof(IrlapDatagramInfo),
	   (byte *) h + h->DH_common.MH_dataOffset, size);
    HugeLMemUnlock(han);
    HugeLMemFree(ConstructOptr(han, ch));
    if (ResolveDatagramAddress(st, addr)) {
	free(out);
	r->DR_ax = SDE_DESTINATION_UNREACHABLE;
	return TRUE;
    }
    for (asize = 0; asize < IRLAP_ADDRESS_LEN && addr[asize]; asize++) {
	;
    }
    memcpy(info->IDI_userAddr, addr, asize);
    info->IDI_addrSize = (byte) asize;
    info->IDI_addrOffset = offsetof(IrlapDatagramInfo, IDI_userAddr);
    left = total;
    off = 0;
    while (left && !fail) {
	n = left > st->IS_maxIFrameSize ? st->IS_maxIFrameSize : left;
	memset(&d, 0, sizeof(d));
	d.DR_bx = sock.native;
	d.DR_cx = n;
	d.DR_si = left;
	d.DR_dsSi = out + off;
	for (tries = 0; IrlapNativeStrategy(NIR_UNITDATA_REQUEST, &d); tries++) {
	    if (d.DR_di != IE_SHORT_OF_RESOURCE || tries > 600) {
		fail = TRUE;
		break;
	    }
	    TimerSleep(1);
	}
	left = (word) (left - n);
	off = (word) (off + n);
    }
    free(out);
    if (fail) {
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
    }
    return fail;
}

/* DR_SOCKET_REGISTER */
static Boolean
Register(DriverRegs *r)
{
    DriverRegs n;
    word port = IRLAP_DEFAULT_PORT;

    if (sock.used) {
	r->DR_ax = SDE_ALREADY_REGISTERED;
	return TRUE;
    }
    memset(&sock, 0, sizeof(sock));
    sock.huge = HugeLMemCreate(25, 100, 7000);
    if (!sock.huge) {
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    sock.domain = (word) r->DR_bx;
    sock.strat = (SocketClientStrategy *) r->DR_farPtr;
    memset(&n, 0, sizeof(n));
    n.DR_ax = port;
    n.DR_farPtr = (void *) SocketIndication;
    n.DR_esDi = NULL;
    n.DR_bx = sock.domain;
    n.DR_dsSi = r->DR_dsSi;
    if (IrlapNativeStrategy(NIR_REGISTER_SOCKET_CLIENT, &n)) {
	HugeLMemDestroy(sock.huge);
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    sock.native = (word) n.DR_bx;
    sock.connectSem = NewSem(0);
    sock.discoverySem = NewSem(0);
    sock.mutex = NewSem(1);
    sock.used = TRUE;
    r->DR_bx = sock.native;
    r->DR_cx = (word) ((sizeof(SequencedHeader) << 8) | (sizeof(DatagramHeader) + sizeof(IrlapDatagramInfo)));
    r->DR_ax = SDE_NO_ERROR;
    return FALSE;
}

static Boolean
Unregister(DriverRegs *r)
{
    DriverRegs n;

    if (!sock.used || r->DR_bx != sock.native) {
	r->DR_ax = SDE_NOT_REGISTERED;
	return TRUE;
    }
    ThreadFreeSem(sock.connectSem);
    ThreadFreeSem(sock.discoverySem);
    ThreadFreeSem(sock.mutex);
    memset(&n, 0, sizeof(n));
    n.DR_bx = sock.native;
    IrlapNativeStrategy(NIR_UNREGISTER, &n);
    if (sock.seq.packet) {
	HugeLMemFree(sock.seq.packet);
    }
    if (sock.dgram.packet) {
	HugeLMemFree(sock.dgram.packet);
    }
    HugeLMemDestroy(sock.huge);
    r->DR_bx = n.DR_bx;
    sock.used = FALSE;
    sock.strat = NULL;
    return FALSE;
}

/* DR_SOCKET_LINK_CONNECT_REQUEST (IrlapSocketConnectRequest): bx = client,
 * cx = timeout (ticks), DR_dsSi = the address, ax = its size */
static Boolean
ConnectRequest(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation((word) r->DR_bx);
    word timeout = (word) r->DR_cx;
    byte addr[IRLAP_ADDRESS_LEN + 1];
    word count, size = (word) r->DR_ax;
    dword dev;
    IrlapQos q;
    DriverRegs n;
    word err;
    Boolean fail = FALSE;

    if (!st || !sock.used) {
	r->DR_ax = SDE_NOT_REGISTERED;
	return TRUE;
    }
    memset(addr, 0, sizeof(addr));
    memcpy(addr, r->DR_dsSi, size > IRLAP_ADDRESS_LEN ? IRLAP_ADDRESS_LEN : size);
    ThreadPSem(sock.mutex);
    IrlapNativeLock(sock.native);
    st->IS_status |= ISS_IRLAP_CONNECT_PROGRESS;
    IrlapNativeUnlock(sock.native);
    if (st->IS_status & ISS_SOCKET_LINK_OPEN) {
	count = st->IS_discoveryLogBlock ?
	    (word) st->IS_discoveryLogBlock->DLB_lastIndex : 0;
    } else {
	count = DoDiscovery(st);
    }
    if (ResolveAddress(st, count, addr, &dev)) {
	err = SDE_CONNECTION_TIMEOUT;
	fail = TRUE;
	goto done;
    }
    if (st->IS_status & ISS_SOCKET_LINK_OPEN) {
	err = (dev == st->IS_destDevAddr) ? SDE_CONNECTION_EXISTS :
	    SDE_MEDIUM_BUSY;
	fail = TRUE;
	goto done;
    }
    st->IS_connFailureCount = 0;
    sock.timedOut = FALSE;
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = dev;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    memset(&n, 0, sizeof(n));
    n.DR_bx = sock.native;
    n.DR_ax = ICF_SOCKET_INIT;
    n.DR_dsSi = &q;
    if (IrlapNativeStrategy(NIR_CONNECT_REQUEST, &n)) {
	err = SDE_INSUFFICIENT_MEMORY;
	fail = TRUE;
	goto done;
    }
    ThreadPTimedSem(sock.connectSem, 0);	/* a stale count */
    if (ThreadPTimedSem(sock.connectSem, timeout) != 0) {
	sock.timedOut = TRUE;
	memset(&n, 0, sizeof(n));
	n.DR_bx = sock.native;
	IrlapNativeStrategy(NIR_DISCONNECT_REQUEST, &n);
	err = SDE_CONNECTION_TIMEOUT;
	fail = TRUE;
	goto done;
    }
    IrlapNativeLock(sock.native);
    st->IS_destDevAddr = dev;
    st->IS_status |= ISS_SOCKET_LINK_OPEN;
    IrlapNativeUnlock(sock.native);
    r->DR_ax = sock.native;
done:
    IrlapNativeLock(sock.native);
    st->IS_status &= ~ISS_IRLAP_CONNECT_PROGRESS;
    IrlapNativeUnlock(sock.native);
    ThreadVSem(sock.mutex);
    if (fail) {
	r->DR_ax = err;
    }
    return fail;
}

/* DR_SOCKET_DISCONNECT_REQUEST */
static Boolean
DisconnectRequest(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation((word) r->DR_bx);
    DriverRegs n;

    if (!st) {
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    ThreadPSem(sock.mutex);
    if (st->IS_status & ISS_SOCKET_LINK_OPEN) {
	IrlapNativeLock(sock.native);
	st->IS_connFailureCount = IRLAP_CONN_FAILURE_THRESHOLD;
	Reconnect(st);
	IrlapNativeUnlock(sock.native);
	memset(&n, 0, sizeof(n));
	n.DR_bx = sock.native;
	IrlapNativeStrategy(NIR_DISCONNECT_REQUEST, &n);
	IrlapNativeLock(sock.native);
	st->IS_status &= ~ISS_SOCKET_LINK_OPEN;
	IrlapNativeUnlock(sock.native);
    }
    ThreadVSem(sock.mutex);
    return FALSE;
}

/* DR_SOCKET_SEND_DATA (IrlapFragmentAndSend): the packet is cut into frames
 * of the negotiated size, each with the bytes left as seqInfo; the packet
 * is the driver's from the call on */
static Boolean
SendData(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation((word) r->DR_bx);
    MemHandle han = (MemHandle) r->DR_dx;
    ChunkHandle ch = (ChunkHandle) r->DR_bp;
    MbufHeader *h;
    byte *data;
    word size, left, off, n;
    int tries;
    DriverRegs d;

    if (!st || !(st->IS_status & ISS_SOCKET_LINK_OPEN)) {
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    HugeLMemLock(han);
    h = LMemDeref(ConstructOptr(han, ch));
    data = (byte *) h + h->MH_dataOffset;
    size = left = h->MH_dataSize;
    off = 0;
    while (left) {
	n = left > st->IS_maxIFrameSize ? st->IS_maxIFrameSize : left;
	memset(&d, 0, sizeof(d));
	d.DR_bx = sock.native;
	d.DR_cx = n;
	d.DR_si = left;
	d.DR_dsSi = data + off;
	for (tries = 0; IrlapNativeStrategy(NIR_DATA_REQUEST, &d); tries++) {
	    if (d.DR_di != IE_SHORT_OF_RESOURCE || tries > 600) {
		HugeLMemUnlock(han);
		HugeLMemFree(ConstructOptr(han, ch));
		r->DR_ax = SDE_INSUFFICIENT_MEMORY;
		return TRUE;
	    }
	    TimerSleep(1);
	}
	left = (word) (left - n);
	off = (word) (off + n);
    }
    (void) size;
    HugeLMemUnlock(han);
    HugeLMemFree(ConstructOptr(han, ch));
    IrlapNativeLock(sock.native);
    Reconnect(st);
    IrlapNativeUnlock(sock.native);
    return FALSE;
}

extern Boolean IrlapSocketAddrCtrl(DriverRegs *r);

static Boolean
GetInfo(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation(sock.native);

    switch ((word) r->DR_ax) {
    case SGIT_ADDR_CTRL:
	return IrlapSocketAddrCtrl(r);
    case SGIT_ADDR_SIZE:
	r->DR_ax = IRLAP_ADDRESS_LEN;
	return FALSE;
    case SGIT_LOCAL_ADDR:
    case SGIT_REMOTE_ADDR: {
	const byte *a = NULL;
	byte *buf = r->DR_farPtr;
	word n;

	if (!st) {
	    r->DR_ax = 0;
	    return FALSE;
	}
	if ((word) r->DR_ax == SGIT_LOCAL_ADDR) {
	    a = st->IS_discoveryXIDFrame.IDXF_discoveryInfo;
	} else if (st->IS_discoveryLogBlock) {
	    a = st->IS_discoveryLogBlock->DLB_log[sock.chosen].DL_info;
	}
	if (!a) {
	    r->DR_ax = 0;
	    return FALSE;
	}
	for (n = 0; n < IRLAP_ADDRESS_LEN && a[n]; n++) {
	    ;
	}
	memcpy(buf, a, n);
	r->DR_ax = n;
	return FALSE;
    }
    case SGIT_MTU:
	r->DR_ax = 0;
	return FALSE;
    default:
	r->DR_ax = 0;
	return FALSE;
    }
}

/* DR_SOCKET_RESOLVE_ADDR: the address is copied if the buffer is big enough */
static Boolean
ResolveAddr(DriverRegs *r)
{
    word size = (word) r->DR_cx;

    if ((word) r->DR_ax >= size) {
	memcpy(r->DR_farPtr, r->DR_dsSi, size);
    }
    return FALSE;
}

Boolean
IrlapSocketStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_SOCKET_REGISTER:		return Register(r);
    case DR_SOCKET_UNREGISTER:		return Unregister(r);
    case DR_SOCKET_LINK_CONNECT_REQUEST: return ConnectRequest(r);
    case DR_SOCKET_DISCONNECT_REQUEST:	return DisconnectRequest(r);
    case DR_SOCKET_SEND_DATA:		return SendData(r);
    case DR_SOCKET_SEND_DATAGRAM:	return SendDatagram(r);
    case DR_SOCKET_RESET_REQUEST: {
	DriverRegs n;

	memset(&n, 0, sizeof(n));
	n.DR_bx = (word) r->DR_ax;
	IrlapNativeStrategy(NIR_RESET_REQUEST, &n);
	return FALSE;
    }
    case DR_SOCKET_GET_INFO:		return GetInfo(r);
    case DR_SOCKET_RESOLVE_ADDR:	return ResolveAddr(r);
    case DR_SOCKET_MEDIUM_ACTIVATED:	return FALSE;
    default:
	r->DR_ax = SDE_UNSUPPORTED_FUNCTION;
	return TRUE;
    }
}
