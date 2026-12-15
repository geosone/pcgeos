/*
 * loopback.c -- after loopback.asm: the loopback socket driver.  It
 * hands what the library sends back to the library: a datagram comes
 * back with its ports swapped (the receiver sees the sender's port as the
 * remote port), data over a connection to the connection's other end.
 * The connections (links and data connections, sending data, closing,
 * accepting) are loopbackUtil.c's table; the address and preference
 * controllers (loopbackAddrCtrl, loopbackPrefCtrl, loopback.ui) follow
 * with the UI of the socket drivers.
 */
#include "loopbackInt.h"
#include <system.h>

LoopbackState Loopback;

/* SCOIndication: call the library's client strategy */
Boolean
LoopbackIndication(word operation, DriverRegs *r)
{
    return Loopback.clientStrategy(operation, r);
}

static Boolean
LoopbackDoNothing(DriverRegs *r)
{
    (void) r;
    return FALSE;
}

static Boolean
LoopbackUnsupported(DriverRegs *r)
{
    (void) r;
    return TRUE;
}

/* DR_SOCKET_REGISTER */
static Boolean
LoopbackRegister(DriverRegs *r)
{
    Loopback.clientStrategy = (SocketClientStrategy *) r->DR_farPtr;
    Loopback.domainHandle = (word) r->DR_bx;
    Loopback.driverType = (byte) r->DR_cx;
    {
	const char *n = r->DR_dsSi;
	word i;

	for (i = 0; n[i] && i < sizeof(Loopback.domainName) - 1; i++)
	    Loopback.domainName[i] = n[i];
	Loopback.domainName[i] = 0;
    }
    r->DR_bx = LOOPBACK_CLIENT_HANDLE;
    r->DR_cx = (sizeof(SequencedHeader) << 8) | sizeof(DatagramHeader);
    r->DR_ax = SDE_NO_ERROR;
    return FALSE;
}

/* DR_SOCKET_UNREGISTER: bx is the domain handle */
static Boolean
LoopbackUnregister(DriverRegs *r)
{
    LoopbackDestroyAllConnections();
    Loopback.domainName[0] = 0;
    r->DR_bx = Loopback.domainHandle;
    return FALSE;
}

/*
 * DR_SOCKET_SEND_DATAGRAM: the ports swap, the domain is ours, the
 * library gets the packet.
 */
static Boolean
LoopbackSendDatagram(DriverRegs *r)
{
    MemHandle han = (MemHandle) r->DR_dx;
    ChunkHandle ch = (ChunkHandle) r->DR_bp;
    DatagramHeader *h;
    word port;
    DriverRegs in;

    HugeLMemLock(han);
    h = LMemDeref(ConstructOptr(han, ch));
    port = h->DH_lport;
    h->DH_lport = h->DH_rport;
    h->DH_rport = port;
    h->DH_common.MH_domain = Loopback.domainHandle;
    HugeLMemUnlock(han);
    memset(&in, 0, sizeof(in));
    in.DR_cx = han;
    in.DR_dx = ch;
    return LoopbackIndication(SCO_RECEIVE_PACKET, &in);
}

/* DR_SOCKET_RESOLVE_ADDR: ax = size of the result buffer at DR_esDi, cx =
 * size of the address at DR_dsSi: the address is its own result when it
 * fits; cx stays its size (the asm's rep movsb left 0 there, so the library
 * took every size for 0) */
static Boolean
LoopbackResolveAddr(DriverRegs *r)
{
    if ((word) r->DR_ax >= (word) r->DR_cx)
	memcpy(r->DR_esDi, r->DR_dsSi, (word) r->DR_cx);
    return FALSE;
}

/* DR_SOCKET_GET_INFO */
static Boolean
LoopbackGetInfo(DriverRegs *r)
{
    switch (r->DR_ax) {
    case SGIT_MEDIA_LIST: {			/* the chunk array in dx:si */
	MediumType *m = ChunkArrayAppend(ConstructOptr(r->DR_dx, r->DR_si),
					 sizeof(MediumType));

	if (!m)
	    return TRUE;
	m->MET_manuf = MANUFACTURER_ID_GEOWORKS;
	m->MET_id = GMID_LOOPBACK;
	return FALSE;
    }
    case SGIT_MEDIUM_AND_UNIT:
	r->DR_cx = MANUFACTURER_ID_GEOWORKS;
	r->DR_dx = GMID_LOOPBACK;
	r->DR_bx = MUT_NONE;
	r->DR_bp = 0;
	return FALSE;
    case SGIT_ADDR_CTRL:
	return TRUE;			/* none (the asm's stc) */
    case SGIT_ADDR_SIZE:
	r->DR_ax = 0;
	return FALSE;
    case SGIT_LOCAL_ADDR:
    case SGIT_REMOTE_ADDR:
	r->DR_ax = 0;			/* no address */
	return FALSE;
    case SGIT_MTU:
	return TRUE;
    case SGIT_PREF_CTRL:
	r->DR_farPtr = NULL;		/* Port32: no preference controller yet */
	return FALSE;
    case SGIT_MEDIUM_CONNECTION: {	/* the medium of dx:bx, a connection? */
	const MediumAndUnit *mau = r->DR_farPtr;
	Boolean none;

	if (!mau || mau->MU_medium.MET_id != GMID_LOOPBACK ||
	    mau->MU_medium.MET_manuf != MANUFACTURER_ID_GEOWORKS)
	    return TRUE;
	LoopbackLock();
	none = !LoopbackHasConnections();
	LoopbackUnlock();
	r->DR_cx = 0;
	return none;
    }
    }
    return TRUE;
}

/* the medium of the loopback is connected (or not): the system is told */
static void
LoopbackNotifyMedium(word notification)
{
    SysSendNotification(SST_MEDIUM, (SysNotificationType) notification,
			MUT_NONE, 0, MANUFACTURER_ID_GEOWORKS, GMID_LOOPBACK);
}

/*
 * DR_SOCKET_ALLOC_CONNECTION: the connection the library will connect
 * is made now, its handle is the library's.
 */
static Boolean
LoopbackAllocConnection(DriverRegs *r)
{
    LoopbackConn *c;

    LoopbackLock();
    c = LoopbackAddConnection(0);
    LoopbackUnlock();
    if (!c) {
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    r->DR_ax = c->handle;
    return FALSE;
}

/*
 * DR_SOCKET_LINK_CONNECT_REQUEST: a link is two connections that know
 * each other; the library hears of the other end (SCO_LINK_OPENED), the
 * link of the caller is the one that is returned.
 */
static Boolean
LoopbackLinkConnect(DriverRegs *r)
{
    LoopbackConn *c1, *c2;
    word h1, h2;
    DriverRegs in;

    LoopbackLock();
    c1 = LoopbackAddConnection(0);
    c2 = c1 ? LoopbackAddConnection(0) : NULL;
    if (!c2) {
	if (c1)
	    c1->handle = 0;
	LoopbackUnlock();
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    h1 = c1->handle;
    h2 = c2->handle;
    c1->remote = h2;
    c2->remote = h1;
    LoopbackUnlock();
    memset(&in, 0, sizeof(in));
    in.DR_dsSi = r->DR_dsSi;
    in.DR_cx = r->DR_ax;
    in.DR_ax = h2;
    in.DR_bx = Loopback.domainHandle;
    LoopbackIndication(SCO_LINK_OPENED, &in);
    LoopbackNotifyMedium(MESN_MEDIUM_CONNECTED);
    r->DR_ax = h1;
    return FALSE;
}

static void
RemoveBoth(word h1, word h2)
{
    LoopbackRemoveConnection(h1);
    LoopbackRemoveConnection(h2);
}

/*
 * DR_SOCKET_DATA_CONNECT_REQUEST: the other end is a connection that asks
 * the library whether somebody listens (SCO_CONNECT_REQUESTED); the
 * request waits until it is accepted (DR_SOCKET_ATTACH) or rejected
 * (DR_SOCKET_REJECT).
 * Deviation: the asm never got here (it did not support
 * DR_SOCKET_ALLOC_CONNECTION), it never confirmed the connection and set
 * the remote connection of the connecting end to a port; the connecting
 * end is the connection that was allocated, it is confirmed.
 */
static Boolean
LoopbackDataConnect(DriverRegs *r)
{
    LoopbackConn *a, *b;
    word ha, hb, timeout = (word) r->DR_cx;
    word remotePort = (word) r->DR_dx, localPort = (word) r->DR_bp;
    SemaphoreHandle sem;
    DriverRegs in;
    Boolean refused, timedOut = FALSE;

    LoopbackLock();
    b = LoopbackFindConnection((word) r->DR_bx);
    if (!b)
	b = LoopbackAddConnection(localPort);
    a = b ? LoopbackAddConnection(localPort) : NULL;
    if (!a) {
	LoopbackUnlock();
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    sem = ThreadAllocSem(0);
    HandleModifyOwner(sem, GeodeGetCodeProcessHandle());
    ha = a->handle;
    hb = b->handle;
    a->sem = sem;
    a->status = LCS_PENDING;
    a->remote = hb;
    b->remote = ha;
    LoopbackUnlock();
    memset(&in, 0, sizeof(in));
    in.DR_ax = ha;
    in.DR_bx = Loopback.domainHandle;
    in.DR_cx = remotePort;
    in.DR_dx = localPort;
    refused = LoopbackIndication(SCO_CONNECT_REQUESTED, &in);
    if (!refused) {
	if (timeout == 0xffff)
	    ThreadPSem(sem);
	else
	    timedOut = ThreadPTimedSem(sem, timeout) != 0;
    }
    LoopbackLock();
    a = LoopbackFindConnection(ha);
    if (!refused && !timedOut && a) {
	a->status &= ~LCS_PENDING;
	refused = (a->status & LCS_DEAD) != 0;
    }
    if (a)
	a->sem = 0;
    ThreadFreeSem(sem);
    if (refused || timedOut || !a) {
	RemoveBoth(ha, hb);
	LoopbackUnlock();
	r->DR_ax = timedOut ? SDE_CONNECTION_TIMEOUT :
	    SDE_CONNECTION_REFUSED;
	return TRUE;
    }
    LoopbackUnlock();
    memset(&in, 0, sizeof(in));
    in.DR_ax = hb;
    in.DR_bx = Loopback.domainHandle;
    LoopbackIndication(SCO_CONNECT_CONFIRMED, &in);
    return FALSE;
}

/*
 * DR_SOCKET_DISCONNECT_REQUEST: a link goes with its other end (both
 * sides hear of it); a data connection closes in one direction (half) or
 * both, the other end is told on a thread of its own.
 * Deviation: when a half close finds the other direction closed, the
 * closing end is told that the connection is over, too.
 */
static Boolean
LoopbackDisconnect(DriverRegs *r)
{
    word h = (word) r->DR_bx, remote;
    LoopbackConn *c, *rc;
    DriverRegs in;

    LoopbackLock();
    c = LoopbackFindConnection(h);
    if (!c) {
	LoopbackUnlock();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    remote = c->remote;
    memset(&in, 0, sizeof(in));
    in.DR_bx = Loopback.domainHandle;
    in.DR_ax = remote;
    if (Loopback.driverType == SDT_LINK) {
	RemoveBoth(h, remote);
	LoopbackUnlock();
	in.DR_cx = SCT_FULL;
	LoopbackIndicationNew(SCO_CONNECTION_CLOSED, &in);
	LoopbackNotifyMedium(MESN_MEDIUM_NOT_CONNECTED);
	return FALSE;
    }
    rc = LoopbackFindConnection(remote);
    if (!rc || (rc->status & LCS_DEAD)) {
	/* both directions are closed: both ends are told (the asm tells
	 * only the other end, the closing end of a half close never heard
	 * that the connection was over) */
	RemoveBoth(h, remote);
	LoopbackUnlock();
	in.DR_cx = SCT_FULL;
	LoopbackIndicationNew(SCO_CONNECTION_CLOSED, &in);
	in.DR_ax = h;
    } else {
	c->status |= LCS_DEAD;
	LoopbackUnlock();
	in.DR_cx = SCT_HALF;
    }
    LoopbackIndicationNew(SCO_CONNECTION_CLOSED, &in);
    return FALSE;
}

/* DR_SOCKET_SEND_DATA: the packet comes back as received on the other end */
static Boolean
LoopbackSendData(DriverRegs *r)
{
    LoopbackConn *c;
    word remote;
    MemHandle han = (MemHandle) r->DR_dx;
    ChunkHandle ch = (ChunkHandle) r->DR_bp;
    SequencedHeader *h;
    DriverRegs in;

    LoopbackLock();
    c = LoopbackFindConnection((word) r->DR_bx);
    if (!c || (c->status & LCS_DEAD)) {
	LoopbackUnlock();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    remote = c->remote;
    LoopbackUnlock();
    HugeLMemLock(han);
    h = LMemDeref(ConstructOptr(han, ch));
    h->SH_common.MH_domain = Loopback.domainHandle;
    h->SH_link = remote;
    HugeLMemUnlock(han);
    memset(&in, 0, sizeof(in));
    in.DR_cx = han;
    in.DR_dx = ch;
    return LoopbackIndication(SCO_RECEIVE_PACKET, &in);
}

/* DR_SOCKET_ATTACH (accepted) and DR_SOCKET_REJECT (not): the connection
 * request that waits goes on */
static Boolean
LoopbackAttach(DriverRegs *r, Boolean attach)
{
    LoopbackConn *c;

    LoopbackLock();
    c = LoopbackFindConnection((word) r->DR_ax);
    if (!c) {
	LoopbackUnlock();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    if (attach)
	c->status &= ~LCS_DEAD;
    else
	c->status |= LCS_DEAD;
    if (c->sem)
	ThreadVSem(c->sem);
    LoopbackUnlock();
    return FALSE;
}

/*
 * DR_SOCKET_RESET_REQUEST (data connections): the connection is gone, the
 * other end hears that it was reset.  (The asm does nothing, the other
 * end of a connection that was reset never found out.)
 */
static Boolean
LoopbackResetRequest(DriverRegs *r)
{
    LoopbackConn *c;
    word remote;
    DriverRegs in;

    if (Loopback.driverType == SDT_LINK)
	return FALSE;
    LoopbackLock();
    c = LoopbackFindConnection((word) r->DR_ax);
    if (!c) {
	LoopbackUnlock();
	return FALSE;
    }
    remote = c->remote;
    RemoveBoth(c->handle, remote);
    LoopbackUnlock();
    memset(&in, 0, sizeof(in));
    in.DR_bx = Loopback.domainHandle;
    in.DR_ax = remote;
    in.DR_cx = SCT_FULL;
    in.DR_dx = SDE_CONNECTION_RESET_BY_PEER;
    LoopbackIndicationNew(SCO_CONNECTION_CLOSED, &in);
    return FALSE;
}

static Boolean
LoopbackInit(DriverRegs *r)
{
    (void) r;
    LoopbackInitConnections();
    return FALSE;
}

Boolean
LoopbackStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:			return LoopbackInit(r);
    case DR_EXIT:			LoopbackExitConnections(); return FALSE;
    case DR_SUSPEND:
    case DR_UNSUSPEND:			return LoopbackDoNothing(r);
    case DR_SOCKET_REGISTER:		return LoopbackRegister(r);
    case DR_SOCKET_UNREGISTER:		return LoopbackUnregister(r);
    case DR_SOCKET_SEND_DATAGRAM:	return LoopbackSendDatagram(r);
    case DR_SOCKET_RESET_REQUEST:	return LoopbackResetRequest(r);
    case DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS:
					return LoopbackDoNothing(r);
    case DR_SOCKET_GET_INFO:		return LoopbackGetInfo(r);
    case DR_SOCKET_RESOLVE_ADDR:	return LoopbackResolveAddr(r);
    case DR_SOCKET_ALLOC_CONNECTION:	return LoopbackAllocConnection(r);
    case DR_SOCKET_LINK_CONNECT_REQUEST: return LoopbackLinkConnect(r);
    case DR_SOCKET_DATA_CONNECT_REQUEST: return LoopbackDataConnect(r);
    case DR_SOCKET_DISCONNECT_REQUEST:	return LoopbackDisconnect(r);
    case DR_SOCKET_SEND_DATA:		return LoopbackSendData(r);
    case DR_SOCKET_ATTACH:		return LoopbackAttach(r, TRUE);
    case DR_SOCKET_REJECT:		return LoopbackAttach(r, FALSE);
    case DR_SOCKET_STOP_DATA_CONNECT:
    case DR_SOCKET_STOP_SEND_DATA:
    case DR_SOCKET_SET_OPTION:
    case DR_SOCKET_GET_OPTION:
    case DR_SOCKET_STOP_RESOLVE:
    case DR_SOCKET_CLOSE_MEDIUM:
    case DR_SOCKET_MEDIUM_CONNECT_REQUEST:
    case DR_SOCKET_MEDIUM_ACTIVATED:
    case DR_SOCKET_SET_MEDIUM_OPTION:
	return LoopbackUnsupported(r);
    }
    return TRUE;
}
