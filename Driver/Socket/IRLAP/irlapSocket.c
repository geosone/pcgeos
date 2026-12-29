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
 * address dialog (IrlapAddressDialog is a hook, see below).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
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
    Boolean		used;
    word		native;			/* the native client handle */
    word		domain;
    SocketClientStrategy *strat;
    SemaphoreHandle	connectSem, discoverySem, mutex;
    HugeLMemHandle	huge;
    optr		packet;			/* reassembly: 0 = none */
    word		bound, cur;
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
 * including this fragment's) and the data; returns TRUE (error) if out of
 * sequence, *done = the packet is complete */
static Boolean
Reassemble(IrlapStation *st, const IrlapIndication *ind, Boolean *done)
{
    word size = (word) (ind->dataSize - 2);
    const byte *frag = ind->data + 2;
    word seq = ind->seqInfo;
    byte *p;

    *done = FALSE;
    if (!sock.packet) {
	/* the first fragment: seqInfo is the size of the packet */
	if (HugeLMemAllocLock(sock.huge, (word) (seq + sizeof(SequencedHeader)),
			      IRLAP_HUGELMEM_WAIT, &sock.packet)) {
	    sock.packet = 0;
	    return TRUE;
	}
	p = LMemDeref(sock.packet);
	((MbufHeader *) p)->MH_dataSize = seq;
	((MbufHeader *) p)->MH_dataOffset = sizeof(SequencedHeader);
	((MbufHeader *) p)->MH_flags = PT_SEQUENCED;
	((MbufHeader *) p)->MH_domain = sock.domain;
	((SequencedHeader *) p)->SH_link = sock.native;
	sock.cur = sizeof(SequencedHeader);
	sock.bound = (word) (seq + sizeof(SequencedHeader));
    } else {
	if (size > seq || sock.cur + seq != sock.bound) {
	    return TRUE;
	}
	HugeLMemLock(OptrToHandle(sock.packet));
	p = LMemDeref(sock.packet);
    }
    memcpy(p + sock.cur, frag, size);
    sock.cur = (word) (sock.cur + size);
    HugeLMemUnlock(OptrToHandle(sock.packet));
    (void) st;
    *done = (size == seq);
    return FALSE;
}

static void
DataIndication(IrlapStation *st, const IrlapIndication *ind)
{
    Boolean done;
    DriverRegs r;
    optr pkt;

    if (ind->dataSize < 2) {
	return;
    }
    if (sock.packet && ind->seqInfo > sock.bound - sock.cur &&
	ind->seqInfo != ind->dataSize - 2) {
	/* not the next fragment; a new packet starts only with a first one */
    }
    if (Reassemble(st, ind, &done)) {
	/* out of sequence (the packets repeated over a disconnection) */
	if (sock.packet && (sock.cur == 0)) {
	    sock.packet = 0;
	}
	return;
    }
    if (!done) {
	return;
    }
    pkt = sock.packet;
    sock.packet = 0;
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
	DataIndication(st, ind);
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
    r->DR_cx = (word) ((sizeof(SequencedHeader) << 8) | sizeof(DatagramHeader));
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
    if (sock.packet) {
	HugeLMemFree(sock.packet);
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

static Boolean
GetInfo(DriverRegs *r)
{
    IrlapStation *st = IrlapNativeStation(sock.native);

    switch ((word) r->DR_ax) {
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
