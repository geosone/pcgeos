/*
 * tcpipSocket.c -- after tcpipSocket.asm: what connects the protocols to the
 * socket library: the packets of datagrams and raw IP that go to the client
 * (SCO_RECEIVE_PACKET), the errors (ICMP) that go to the library, loading
 * the socket library when a packet comes for a domain nobody registered
 * (the driver was loaded by someone else, e.g. a link driver).
 *
 * The TCP connections: the socket list (TcpSocket, tcpipInt.h) with its
 * output queue (the data buffers that are not acked) and, for a link
 * connection, its input queue; the TCB glue the TCP code calls (TSocket...).
 *
 * Port32: the list is a malloc'd list under the semaphore sockLock (the
 * asm's LMem block with MemLockExcl/Shared: one lock for both), the
 * connection handle is a number of its own, the queues are lists of
 * records.  The client of the socket library is told without the lock
 * (the asm called it with the block locked).
 */
#include "tcpipInt.h"

/* a packet for the client of the given kind (TCI_data or TCI_rawIp): its
 * header says whose it is, the client's strategy takes it over */
static void
SetHeaderAndDeliver(ClientInfo *ci, byte flags, optr buffer)
{
    MbufHeader *h;
    DriverRegs r;

    HugeLMemLock(OptrToHandle(buffer));
    h = LMemDeref(buffer);
    h->MH_domain = ci->CI_domain;
    h->MH_flags = flags;
    HugeLMemUnlock(OptrToHandle(buffer));
    memset(&r, 0, sizeof(r));
    r.DR_cx = OptrToHandle(buffer);
    r.DR_dx = OptrToChunk(buffer);
    ci->CI_entry(SCO_RECEIVE_PACKET, &r);
}

/*
 * TSocketLoadSocketLibrary: the socket library is loaded and told about the
 * domain of the driver (SCO_ADD_DOMAIN); connType is SDT_DATA or SDT_LINK.
 * The registration semaphore is held by the caller.  TRUE: it failed.
 */
Boolean
TSocketLoadSocketLibrary(byte connType)
{
    GeodeLoadError err;
    GeodeHandle lib;
    SocketClientStrategy *entry;
    DriverRegs r;
    word mask = connType == SDT_DATA ? RS_DATA : RS_LINK;
    Boolean failed;

    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("socket.geo", 0, 0, &err);
    FilePopDir();
    if (!lib)
	return TRUE;
    entry = (SocketClientStrategy *) ProcGetLibraryEntry(lib, 0);
    memset(&r, 0, sizeof(r));
    failed = entry(SCO_GET_PROTOCOL, &r) ||
	(word) r.DR_cx != TCPIP_PROTO_MAJOR ||
	(word) r.DR_dx > TCPIP_PROTO_MINOR;
    if (!failed) {
	ClientInfo *ci = connType == SDT_DATA ? &Tcpip.clients.TCI_data :
	    &Tcpip.clients.TCI_link;

	memset(&r, 0, sizeof(r));
	r.DR_ax = mask;
	r.DR_cx = (TCPIP_SEQUENCED_PACKET_HDR_SIZE << 8) |
	    TCPIP_DATAGRAM_PACKET_HDR_SIZE;
	r.DR_dx = connType;
	r.DR_dsSi = (void *) (connType == SDT_DATA ? TCPIP_DOMAIN_STRING :
			      TCPIP_LINK_DOMAIN_STRING);
	r.DR_esDi = (void *) TcpipStrategy;
	r.DR_bp = GeodeGetCodeProcessHandle();
	failed = entry(SCO_ADD_DOMAIN, &r);
	if (!failed) {
	    Tcpip.regStatus |= mask;
	    ci->CI_domain = (word) r.DR_bx;
	    ci->CI_entry = (SocketClientStrategy *) r.DR_farPtr;
	}
    }
    GeodeFreeLibrary(lib);
    return failed;
}

/*
 * TSocketRecvUdpInput: a datagram for the data client.  0, or the error
 * (the client is not there and cannot be loaded): the datagram is not
 * the client's then, the caller sends the ICMP error.
 */
word _pascal
TSocketRecvUdpInput(optr dataBuffer)
{
    word error = 0;

    ThreadPSem(Tcpip.regSem);
    if (!(Tcpip.regStatus & RS_DATA) && TSocketLoadSocketLibrary(SDT_DATA))
	error = SDE_DESTINATION_UNREACHABLE;
    else
	SetHeaderAndDeliver(&Tcpip.clients.TCI_data, PT_DATAGRAM,
			    dataBuffer);
    ThreadVSem(Tcpip.regSem);
    return error;
}

/* TSocketRecvRawInput: an IP datagram for the raw IP client (free if it
 * is not there) */
void _pascal
TSocketRecvRawInput(optr dataBuffer)
{
    if (!(Tcpip.regStatus & RS_RAW_IP)) {
	HugeLMemFree(dataBuffer);
	return;
    }
    SetHeaderAndDeliver(&Tcpip.clients.TCI_rawIp, RIF_IP_HEADER, dataBuffer);
}

/* TSocketNotifyError: an ICMP error for a port of the data client */
void _pascal
TSocketNotifyError(word code, word lport)
{
    DriverRegs r;

    if (!(Tcpip.regStatus & RS_DATA))
	return;
    memset(&r, 0, sizeof(r));
    r.DR_ax = code;
    r.DR_bx = lport;
    r.DR_dx = Tcpip.clients.TCI_data.CI_domain;
    Tcpip.clients.TCI_data.CI_entry(SCO_EXCEPTION, &r);
}


/*
 * The socket list
 */
void
TSocketLockList(void)
{
    ThreadPSem(Tcpip.sockLock);
}

void
TSocketUnlockList(void)
{
    ThreadVSem(Tcpip.sockLock);
}

static SemaphoreHandle
NewSem(word value)
{
    SemaphoreHandle sem = ThreadAllocSem(value);

    HandleModifyOwner(sem, GeodeGetCodeProcessHandle());
    return sem;
}

Boolean
TSocketCreateSocketList(void)
{
    Tcpip.sockLock = NewSem(1);
    Tcpip.sockets = NULL;
    Tcpip.numSockets = 0;
    Tcpip.lastHandle = 0;
    return FALSE;
}

word
TSocketGetNumSockets(void)
{
    word n;

    if (!Tcpip.sockLock)
	return 0;
    TSocketLockList();
    n = Tcpip.numSockets;
    TSocketUnlockList();
    return n;
}

TcpSocket *
TSocketFindHandleNoLock(word connection)
{
    TcpSocket *s;

    for (s = Tcpip.sockets; s; s = s->next)
	if (s->handle == connection)
	    return s;
    return NULL;
}

/* TRUE if the connection exists */
Boolean
TSocketExists(word connection)
{
    Boolean found;

    TSocketLockList();
    found = TSocketFindHandleNoLock(connection) != NULL;
    TSocketUnlockList();
    return found;
}

/* TSocketWakeWaiter: store the error and wake the thread that waits */
void _pascal
TSocketWakeWaiter(TcpSocketRef s, word code)
{
    s->error = code;
    if (s->waiter) {
	s->waiter = TCPIP_NO_WAITER;
	ThreadVSem(s->sem);
    }
}

/* the connection handle of a connection, or 0 */
static word
FindConnectionNoLock(dword remoteAddr, word lport, word rport)
{
    TcpSocket *s;

    for (s = Tcpip.sockets; s; s = s->next)
	if (s->localPort == lport && s->remotePort == rport &&
	    s->remoteAddr == remoteAddr)
	    return s->handle;
    return 0;
}

word _pascal
TSocketFindConnection(dword remoteAddr, dword localAddr, word lport,
		      word rport)
{
    word h;

    (void) localAddr;
    TSocketLockList();
    h = FindConnectionNoLock(remoteAddr, lport, rport);
    TSocketUnlockList();
    return h;
}

Boolean
TSocketFindDuplicate(dword remoteAddr, word lport, word rport)
{
    return TSocketFindConnection(remoteAddr, 0, lport, rport) != 0;
}

/* an open connection to the host with the ports; TRUE if there is one */
Boolean
TSocketFindOpenConnection(dword remoteAddr, word lport, word rport,
			  word *connection)
{
    TcpSocket *s;
    Boolean found = FALSE;

    TSocketLockList();
    for (s = Tcpip.sockets; s; s = s->next)
	if (s->localPort == lport && s->remotePort == rport &&
	    s->remoteAddr == remoteAddr) {
	    if (s->state == TSS_OPEN) {
		*connection = s->handle;
		found = TRUE;
	    }
	    break;
	}
    TSocketUnlockList();
    return found;
}

/* TSocketFindSocketOfDomain: a connection that uses the type of client */
Boolean
TSocketFindSocketOfDomain(word type)
{
    TcpSocket *s;
    Boolean found = FALSE;

    TSocketLockList();
    for (s = Tcpip.sockets; s; s = s->next) {
	if (s->state == TSS_DEAD)
	    continue;
	if (s->linkConn ? type == SDT_LINK : type != SDT_LINK) {
	    found = TRUE;
	    break;
	}
    }
    TSocketUnlockList();
    return found;
}

Boolean
TSocketCheckLinkBusy(word link)
{
    TcpSocket *s;
    Boolean busy = FALSE;

    TSocketLockList();
    for (s = Tcpip.sockets; s; s = s->next)
	if (s->state != TSS_DEAD && s->link == link) {
	    busy = TRUE;
	    break;
	}
    TSocketUnlockList();
    return busy;
}

/*
 * Taking a connection apart (the list is locked): its output queue and
 * input queue buffers, its TCB, its semaphore.
 */
static void
FreeBuffers(TcpBufElt *e)
{
    while (e) {
	TcpBufElt *next = e->next;

	HugeLMemFree(e->data);
	Free(e);
	e = next;
    }
}

static void
Destroy(TcpSocket *s)
{
    TcpSocket **p;

    for (p = &Tcpip.sockets; *p && *p != s; p = &(*p)->next)
	;
    if (*p)
	*p = s->next;
    Tcpip.numSockets--;
    ThreadFreeSem(s->sem);
    FreeBuffers(s->outHead);
    FreeBuffers(s->inHead);
    if (OptrToHandle(s->tcb))
	TcpFreeTCB(s->tcb);
    Free(s);
}

void _pascal
TSocketDestroyAllConnections(void)
{
    TSocketLockList();
    while (Tcpip.sockets)
	Destroy(Tcpip.sockets);
    TSocketUnlockList();
}

void
TSocketDestroySocketList(void)
{
    TSocketDestroyAllConnections();
    ThreadFreeSem(Tcpip.sockLock);
    Tcpip.sockLock = 0;
}

void
TSocketDestroyConnection(word connection)
{
    TcpSocket *s;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	Destroy(s);
    TSocketUnlockList();
}

/* TSocketCreateConnection: a new connection; TRUE: *result is the error,
 * else the handle */
Boolean
TSocketCreateConnection(word *result)
{
    TcpSocket *s = Alloc(sizeof(*s));

    if (!s) {
	*result = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    memset(s, 0, sizeof(*s));
    s->state = TSS_NEW;
    s->maxData = DEFAULT_OUTPUT_QUEUE_MAX;
    s->sem = NewSem(0);
    TSocketLockList();
    do {
	if (++Tcpip.lastHandle == 0)
	    Tcpip.lastHandle = 1;
    } while (TSocketFindHandleNoLock(Tcpip.lastHandle));
    s->handle = Tcpip.lastHandle;
    s->next = Tcpip.sockets;
    Tcpip.sockets = s;
    Tcpip.numSockets++;
    TSocketUnlockList();
    *result = s->handle;
    return FALSE;
}

/* a TCB: a HugeLMem chunk that is cleared and set up */
static Boolean
CreateTCB(TcpSocket *s)
{
    optr tcb;

    if (HugeLMemAllocLock(Tcpip.hugeLMemBlock, TCB_BLOCK_SIZE,
			  HUGELMEM_ALLOC_WAIT_TIME, &tcb))
	return TRUE;
    memset(LMemDeref(tcb), 0, TCB_BLOCK_SIZE);
    TcpInitTCB(LMemDeref(tcb), s->localAddr, s->remoteAddr, s->localPort,
	       s->remotePort);
    HugeLMemUnlock(OptrToHandle(tcb));
    s->tcb = tcb;
    return FALSE;
}

/*
 * TSocketStoreConnectionInfo: the addresses, ports and link of a connection
 * and its TCB.  TRUE: *error is why not.
 */
Boolean
TSocketStoreConnectionInfo(word link, word connection, dword remoteAddr,
			   word rport, word lport, word *error)
{
    TcpSocket *s;
    LinkControlBlock *lcb;
    Boolean linkOpen;
    dword localAddr;

    lcb = LinkTableGetEntry(link);
    linkOpen = lcb->LCB_state == LS_OPEN;
    localAddr = lcb->LCB_localAddr;
    LinkTableUnlock();
    TSocketLockList();
    if (FindConnectionNoLock(remoteAddr, lport, rport)) {
	TSocketUnlockList();
	*error = SDE_CONNECTION_EXISTS;
	return TRUE;
    }
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	*error = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    if (s->error == SDE_INTERRUPTED) {
	TSocketUnlockList();
	*error = SDE_INTERRUPTED;
	return TRUE;
    }
    s->remoteAddr = remoteAddr;
    s->remotePort = rport;
    s->localPort = lport;
    s->link = link;
    s->localAddr = localAddr;
    if (!linkOpen || CreateTCB(s)) {
	TSocketUnlockList();
	*error = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    if (lport == GEOS_WELL_KNOWN_TCP_PORT)
	s->linkConn = TRUE;
    TSocketUnlockList();
    *error = link;
    return FALSE;
}

/* TSocketToTCB: the TCB of a connection (0: none) */
optr _pascal
TSocketToTCB(word connection)
{
    TcpSocket *s;
    optr tcb = 0;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	tcb = s->tcb;
    TSocketUnlockList();
    return tcb;
}

/* the state to set and the semaphore the caller waits on */
TcpSocket *
TSocketSetStateAndGetSem(word connection, byte state, SemaphoreHandle *sem)
{
    TcpSocket *s;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s) {
	s->state = state;
	s->waiter = TCPIP_WAITER_EXISTS;
	*sem = s->sem;
    }
    TSocketUnlockList();
    return s;
}

/*
 * TSocketCheckIfConnected: what a wait for a connection ended with:
 * waitResult is that of the wait.  TRUE: it failed, *error says why.
 */
Boolean
TSocketCheckIfConnected(word connection, word waitResult)
{
    TcpSocket *s;
    Boolean failed;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	return TRUE;
    }
    if (waitResult != 0) {
	s->state = TSS_DEAD;
	s->destructTime = CONNECTION_DESTRUCT_TIME;
	s->waiter = TCPIP_NO_WAITER;
	s->error = SDE_CONNECTION_TIMEOUT;
	failed = TRUE;
    } else
	failed = s->state != TSS_OPEN;
    TSocketUnlockList();
    return failed;
}

/* the error of a connection */
word
TSocketGetError(word connection)
{
    TcpSocket *s;
    word e = SDE_INVALID_CONNECTION_HANDLE;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	e = s->error;
    TSocketUnlockList();
    return e;
}

/*
 * Calls of the client of the socket library, without the list locked.
 */
static Boolean
Notify(ClientInfo *ci, word op, DriverRegs *r)
{
    if (!ci->CI_entry)
	return FALSE;
    return ci->CI_entry(op, r);
}

static void
NotifyConn(ClientInfo *ci, word op, word connection, word closeType,
	   word error)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = connection;
    r.DR_bx = ci->CI_domain;
    r.DR_cx = closeType;
    r.DR_dx = error;
    Notify(ci, op, &r);
}

/* TSocketIsConnected: the connection is established */
void _pascal
TSocketIsConnected(word connection)
{
    TcpSocket *s;
    byte old;
    dword remote;
    Boolean link;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s || s->error == SDE_INTERRUPTED) {
	TSocketUnlockList();
	return;
    }
    old = s->state;
    s->state = TSS_OPEN;
    link = s->localPort == GEOS_WELL_KNOWN_TCP_PORT;
    remote = s->remoteAddr;
    if (!link && s->waiter) {
	s->waiter = TCPIP_NO_WAITER;
	ThreadVSem(s->sem);
	TSocketUnlockList();
	return;
    }
    TSocketUnlockList();
    if (!link) {
	NotifyConn(&Tcpip.clients.TCI_data, SCO_CONNECT_CONFIRMED,
		   connection, 0, 0);
	return;
    }
    /* a link connection: the link client is told (it is loaded if it is
     * not there yet) */
    {
	DriverRegs r;

	ThreadPSem(Tcpip.regSem);
	if (!(Tcpip.regStatus & RS_LINK) &&
	    TSocketLoadSocketLibrary(SDT_LINK)) {
	    TSocketLockList();
	    s = TSocketFindHandleNoLock(connection);
	    if (s)
		s->state = TSS_CLOSED;
	    TSocketUnlockList();
	    TcpipSendMsg(MSG_TCPIP_CLOSE_CONNECTION_ASM, connection, 0, 0,
			 FALSE);
	    ThreadVSem(Tcpip.regSem);
	    return;
	}
	memset(&r, 0, sizeof(r));
	r.DR_dsSi = &remote;
	r.DR_cx = IP_ADDR_SIZE;
	r.DR_ax = connection;
	r.DR_bx = Tcpip.clients.TCI_link.CI_domain;
	Notify(&Tcpip.clients.TCI_link,
	       old == TSS_CONNECTING ? SCO_CONNECT_CONFIRMED : SCO_LINK_OPENED,
	       &r);
	ThreadVSem(Tcpip.regSem);
    }
}

/*
 * TSocketIsDisconnected: the connection is closed (closeType SCT_FULL),
 * or the peer will send no more (SCT_HALF).  A thread that waits for the
 * close is woken, otherwise the client is told.  destroyOK: the
 * connection goes (after a while if somebody waits).
 */
void _pascal
TSocketIsDisconnected(word connection, word error, SocketCloseType closeType,
		      Boolean destroyOK)
{
    TcpSocket *s;
    byte old;
    word port, waiter;
    SemaphoreHandle sem;
    Boolean link;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	return;
    }
    if (s->error == SDE_INTERRUPTED)
	error = SDE_INTERRUPTED;
    else
	s->error = error;
    port = s->localPort;
    link = port == GEOS_WELL_KNOWN_TCP_PORT;
    old = s->state;
    if (link && closeType != SCT_FULL) {
	TSocketUnlockList();
	/* the link client's half close is the connection's */
	DriverRegs r;

	memset(&r, 0, sizeof(r));
	r.DR_ax = SCT_HALF;
	r.DR_bx = connection;
	TcpipStrategy(DR_SOCKET_DISCONNECT_REQUEST, &r);
	return;
    }
    if (closeType != SCT_HALF)
	s->state = TSS_DEAD;
    if (!link && s->state == TSS_DISCONNECTING && s->waiter) {
	TSocketUnlockList();
	return;
    }
    if (closeType != SCT_HALF && s->pendingData)
	ThreadVSem(s->sendSem);
    waiter = s->waiter;
    s->waiter = TCPIP_NO_WAITER;
    sem = s->sem;
    TSocketUnlockList();
    if (waiter) {
	ThreadVSem(sem);
	if (destroyOK) {
	    TSocketLockList();
	    s = TSocketFindHandleNoLock(connection);
	    if (s)
		s->destructTime = CONNECTION_DESTRUCT_TIME;
	    TSocketUnlockList();
	}
	return;
    }
    if (!link) {
	if (old != TSS_DEAD)
	    NotifyConn(&Tcpip.clients.TCI_data,
		       old == TSS_CONNECTING ? SCO_CONNECT_FAILED :
		       SCO_CONNECTION_CLOSED, connection, closeType, error);
    } else if (old < TSS_CONNECT_REQUESTED) {
	NotifyConn(&Tcpip.clients.TCI_link,
		   old == TSS_CONNECTING ? SCO_CONNECT_FAILED :
		   SCO_CONNECTION_CLOSED, connection, SCT_FULL, error);
    }
    if (closeType != SCT_HALF && destroyOK)
	TSocketDestroyConnection(connection);
}

word _pascal
TSocketIsDead(word connection)
{
    TcpSocket *s;
    word dead = 0;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s && s->state == TSS_DEAD)
	dead = 1;
    TSocketUnlockList();
    return dead;
}

void _pascal
TSocketGetInfo(word connection, byte *src, byte *dst, word *lport,
	       word *rport)
{
    TcpSocket *s;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s) {
	*lport = s->localPort;
	*rport = s->remotePort;
	memcpy(src, &s->localAddr, IP_ADDR_SIZE);
	memcpy(dst, &s->remoteAddr, IP_ADDR_SIZE);
    }
    TSocketUnlockList();
}

word _pascal
TSocketGetLink(word connection)
{
    TcpSocket *s;
    word link = 0;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	link = s->link;
    TSocketUnlockList();
    return link;
}

/* the address of the connection for SGIT_LOCAL_ADDR / SGIT_REMOTE_ADDR:
 * cx is the connection, farPtr the buffer; TRUE: no such connection */
Boolean
TSocketGetAddr(DriverRegs *r, Boolean local)
{
    TcpSocket *s;
    Boolean found;

    TSocketLockList();
    s = TSocketFindHandleNoLock((word) r->DR_cx);
    found = s != NULL;
    if (s)
	memcpy(r->DR_farPtr, local ? (void *) &s->localAddr :
	       (void *) &s->remoteAddr, IP_ADDR_SIZE);
    TSocketUnlockList();
    if (!found)
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
    return !found;
}

/* the room the data client has for a connection's input (its receive
 * buffer, SCIT_RECV_BUF) */
static dword
DataRecvSpace(word connection)
{
    DriverRegs r;
    ClientInfo *ci = &Tcpip.clients.TCI_data;

    if (!ci->CI_entry)
	return 0xffffffffUL;
    memset(&r, 0, sizeof(r));
    r.DR_ax = 0;		/* SCIT_RECV_BUF */
    r.DR_bx = connection;
    r.DR_dx = ci->CI_domain;
    ci->CI_entry(SCO_GET_INFO, &r);
    return (word) r.DR_ax | ((dword) (word) r.DR_dx << 16);
}

/* TSocketGetRecvWin: the room for input */
dword _pascal
TSocketGetRecvWin(word connection)
{
    TcpSocket *s;
    dword win;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	return 0;
    }
    if (s->linkConn) {
	/* what the input queue leaves of 64K */
	win = 0xffff;
	win = win > s->bytesRecvd ? win - s->bytesRecvd : 0;
	TSocketUnlockList();
	return win;
    }
    TSocketUnlockList();
    return DataRecvSpace(connection);
}

/*
 * The link connection's input: the buffers are kept until they make a
 * packet (the first two bytes of a packet are its size, in the order of
 * the 16 bit machines); a packet is delivered to the link client in a
 * buffer of its own.
 */
static word
LittleWord(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

/* take n bytes from the front of the input queue (the list is locked) */
static void
CopyLinkInput(TcpSocket *s, byte *dest, word n)
{
    while (n && s->inHead) {
	TcpBufElt *e = s->inHead;
	MbufHeader *h;
	word take;

	HugeLMemLock(OptrToHandle(e->data));
	h = LMemDeref(e->data);
	take = h->MH_dataSize < n ? h->MH_dataSize : n;
	memcpy(dest, (byte *) h + h->MH_dataOffset, take);
	h->MH_dataOffset += take;
	h->MH_dataSize -= take;
	dest += take;
	n -= take;
	if (h->MH_dataSize) {
	    HugeLMemUnlock(OptrToHandle(e->data));
	    break;
	}
	HugeLMemUnlock(OptrToHandle(e->data));
	HugeLMemFree(e->data);
	s->inHead = e->next;
	if (!s->inHead)
	    s->inTail = NULL;
	Free(e);
    }
}

/* the packets that are complete go to the link client */
static void
DeliverLinkInput(word connection)
{
    TcpSocket *s;

    for (;;) {
	word size;
	optr buf;
	MbufHeader *h;
	SequencedHeader *sh;
	ClientInfo *ci = &Tcpip.clients.TCI_link;
	DriverRegs r;

	TSocketLockList();
	s = TSocketFindHandleNoLock(connection);
	if (!s) {
	    TSocketUnlockList();
	    return;
	}
	if (!s->packetSize) {
	    byte b[2];

	    if (s->bytesRecvd < 2) {
		TSocketUnlockList();
		return;
	    }
	    CopyLinkInput(s, b, 2);
	    s->bytesRecvd -= 2;
	    s->packetSize = LittleWord(b);
	}
	size = s->packetSize;
	if (size > s->bytesRecvd) {
	    TSocketUnlockList();
	    return;
	}
	if (HugeLMemAllocLock(Tcpip.hugeLMemBlock,
			      size + sizeof(SequencedHeader),
			      HUGELMEM_ALLOC_WAIT_TIME, &buf)) {
	    TSocketUnlockList();
	    return;
	}
	h = LMemDeref(buf);
	h->MH_flags = PT_SEQUENCED;
	h->MH_dataOffset = sizeof(SequencedHeader);
	h->MH_dataSize = size;
	h->MH_domain = ci->CI_domain;
	sh = (SequencedHeader *) h;
	sh->SH_link = connection;
	CopyLinkInput(s, (byte *) h + sizeof(SequencedHeader), size);
	s->packetSize = 0;
	s->bytesRecvd -= size;
	TSocketUnlockList();
	HugeLMemUnlock(OptrToHandle(buf));
	memset(&r, 0, sizeof(r));
	r.DR_cx = OptrToHandle(buf);
	r.DR_dx = OptrToChunk(buf);
	Notify(ci, SCO_RECEIVE_PACKET, &r);
    }
}

/* a buffer of a link connection's input; the result is what is left of it
 * unprocessed (bytes in the queue) */
static word
RecvLinkInput(word connection, optr buffer)
{
    TcpSocket *s;
    MbufHeader *h;
    word size, left;
    TcpBufElt *e;

    HugeLMemLock(OptrToHandle(buffer));
    h = LMemDeref(buffer);
    size = h->MH_dataSize;
    HugeLMemUnlock(OptrToHandle(buffer));
    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s || !size || !(e = Alloc(sizeof(*e)))) {
	left = s ? s->bytesRecvd : 0;
	TSocketUnlockList();
	HugeLMemFree(buffer);
	return left;
    }
    e->data = buffer;
    e->next = NULL;
    if (s->inTail)
	s->inTail->next = e;
    else
	s->inHead = e;
    s->inTail = e;
    s->bytesRecvd += size;
    TSocketUnlockList();
    DeliverLinkInput(connection);
    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    left = s ? s->bytesRecvd : 0;
    TSocketUnlockList();
    return left;
}

/*
 * TSocketRecvInput: a segment's data for the connection goes to the client.
 * The result is the room the client has for more.
 */
dword _pascal
TSocketRecvInput(optr dataBuffer, word connection)
{
    TcpSocket *s;
    DriverRegs r;
    Boolean link;
    MbufHeader *h;
    SequencedHeader *sh;
    word size;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    link = s && s->linkConn;
    TSocketUnlockList();
    if (!s) {
	HugeLMemFree(dataBuffer);
	return 0;
    }
    if (link) {
	word used = 0;

	if (!(Tcpip.regStatus & RS_LINK))
	    HugeLMemFree(dataBuffer);
	else
	    used = RecvLinkInput(connection, dataBuffer);
	return 0xffff > used ? 0xffff - used : 0;
    }
    HugeLMemLock(OptrToHandle(dataBuffer));
    h = LMemDeref(dataBuffer);
    sh = (SequencedHeader *) h;
    sh->SH_link = connection;
    h->MH_domain = Tcpip.clients.TCI_data.CI_domain;
    h->MH_flags = PT_SEQUENCED;
    size = h->MH_dataSize;
    HugeLMemUnlock(OptrToHandle(dataBuffer));
    if (!size) {
	HugeLMemFree(dataBuffer);
	return DataRecvSpace(connection);
    }
    memset(&r, 0, sizeof(r));
    r.DR_cx = OptrToHandle(dataBuffer);
    r.DR_dx = OptrToChunk(dataBuffer);
    Notify(&Tcpip.clients.TCI_data, SCO_RECEIVE_PACKET, &r);
    return (word) r.DR_ax | ((dword) (word) r.DR_dx << 16);
}

/*
 * A connection request from the peer: the connection is made, the client
 * (a data client) is asked whether somebody listens.  The result is the
 * handle (0: refused).
 */
word _pascal
TSocketProcessConnectRequest(dword remoteAddr, word rport, word lport,
			     word link)
{
    word connection, error, result = 0;
    Boolean isLink = rport == GEOS_WELL_KNOWN_TCP_PORT;
    TcpSocket *s;

    ThreadPSem(Tcpip.regSem);
    if (!isLink && !(Tcpip.regStatus & RS_DATA) &&
	TSocketLoadSocketLibrary(SDT_DATA))
	goto exit;
    if (TSocketCreateConnection(&connection))
	goto exit;
    if (TSocketStoreConnectionInfo(link, connection, remoteAddr, rport, lport,
				   &error)) {
	TSocketLockList();
	s = TSocketFindHandleNoLock(connection);
	if (s) {
	    s->state = TSS_DEAD;
	    s->destructTime = CONNECTION_DESTRUCT_TIME;
	}
	TSocketUnlockList();
	if (error == SDE_CONNECTION_EXISTS) {
	    /* a repeated request: it is the connection that is there */
	    TSocketLockList();
	    result = FindConnectionNoLock(remoteAddr, lport, rport);
	    TSocketUnlockList();
	}
	goto exit;
    }
    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	s->state = TSS_CONNECT_REQUESTED;
    TSocketUnlockList();
    if (isLink) {
	TcpipSendMsg(MSG_TCPIP_ACCEPT_CONNECTION_ASM, connection, 0, 0,
		     FALSE);
	result = connection;
    } else {
	DriverRegs r;

	memset(&r, 0, sizeof(r));
	r.DR_ax = connection;
	r.DR_bx = Tcpip.clients.TCI_data.CI_domain;
	r.DR_cx = lport;
	r.DR_dx = rport;
	if (Notify(&Tcpip.clients.TCI_data, SCO_CONNECT_REQUESTED, &r)) {
	    TSocketLockList();
	    s = TSocketFindHandleNoLock(connection);
	    if (s) {
		s->state = TSS_DEAD;
		s->destructTime = CONNECTION_DESTRUCT_TIME;
	    }
	    TSocketUnlockList();
	} else
	    result = connection;
    }
exit:
    ThreadVSem(Tcpip.regSem);
    return result;
}

/*
 * The output queue: the data the client gave, until it is acked.
 */

/* TSocketMarkPacketBoundary: the size of the packet goes in front of its
 * data (link connections) */
static void
MarkPacketBoundary(optr buf, word size)
{
    MbufHeader *h;
    byte *p;

    HugeLMemLock(OptrToHandle(buf));
    h = LMemDeref(buf);
    h->MH_dataOffset -= 2;
    p = (byte *) h + h->MH_dataOffset;
    p[0] = (byte) size;
    p[1] = (byte) (size >> 8);
    h->MH_dataSize = size + 2;
    HugeLMemUnlock(OptrToHandle(buf));
}

/*
 * TSocketNewOutputData: the buffer goes to the output queue.  The result is
 * SDE_NO_ERROR (queued), NEW_OUTPUT_FULL (no room, the caller waits) or
 * an error.
 */
word
TSocketNewOutputData(word connection, word size, optr data)
{
    TcpSocket *s;
    TcpBufElt *e;
    word result = SDE_NO_ERROR;
    dword total;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s || s->state != TSS_OPEN) {
	TSocketUnlockList();
	return SDE_CONNECTION_RESET;
    }
    total = (dword) s->outSize + size + 2;
    if (total > 0xffff || s->maxData < s->outSize) {
	TSocketUnlockList();
	return NEW_OUTPUT_FULL;
    }
    e = Alloc(sizeof(*e));
    if (!e) {
	TSocketUnlockList();
	return SDE_INSUFFICIENT_MEMORY;
    }
    if (s->linkConn) {
	MarkPacketBoundary(data, size);
	size += 2;
    }
    e->data = data;
    e->next = NULL;
    if (s->outTail)
	s->outTail->next = e;
    else
	s->outHead = e;
    s->outTail = e;
    s->outSize += size;
    TSocketUnlockList();
    return result;
}

word _pascal
TSocketGetOutputSize(word connection)
{
    TcpSocket *s;
    word size = 0;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s)
	size = s->outSize;
    TSocketUnlockList();
    return size;
}

/* len bytes of the output queue from the offset off */
void _pascal
TSocketGetOutputData(byte *buffer, word off, word len, word connection)
{
    TcpSocket *s;
    TcpBufElt *e;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    for (e = s ? s->outHead : NULL; e && len; e = e->next) {
	MbufHeader *h;
	word avail, take;

	HugeLMemLock(OptrToHandle(e->data));
	h = LMemDeref(e->data);
	avail = h->MH_dataSize;
	if (off >= avail) {
	    off -= avail;
	} else {
	    take = avail - off;
	    if (take > len)
		take = len;
	    memcpy(buffer, (byte *) h + h->MH_dataOffset + off, take);
	    buffer += take;
	    len -= take;
	    off = 0;
	}
	HugeLMemUnlock(OptrToHandle(e->data));
    }
    TSocketUnlockList();
}

/*
 * TSocketDropAckedData: numBytes of the output queue are acked.  The result
 * is how many bytes were data; *finAcked is set when the FIN was acked
 * (more was acked than there was data, and the connection was closing).
 */
word _pascal
TSocketDropAckedData(word connection, word numBytes, word *finAcked)
{
    TcpSocket *s;
    word drop = numBytes, left;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	return 0;
    }
    if (s->outSize >= numBytes)
	left = s->outSize - numBytes;
    else {
	drop = s->outSize;
	left = 0;
	if (s->state == TSS_DISCONNECTING)
	    *finAcked = TRUE;
    }
    s->outSize = left;
    {
	word n = drop;

	while (n && s->outHead) {
	    TcpBufElt *e = s->outHead;
	    MbufHeader *h;
	    word take;

	    HugeLMemLock(OptrToHandle(e->data));
	    h = LMemDeref(e->data);
	    take = h->MH_dataSize < n ? h->MH_dataSize : n;
	    h->MH_dataOffset += take;
	    h->MH_dataSize -= take;
	    n -= take;
	    HugeLMemUnlock(OptrToHandle(e->data));
	    if (!h->MH_dataSize) {
		s->outHead = e->next;
		if (!s->outHead)
		    s->outTail = NULL;
		HugeLMemFree(e->data);
		Free(e);
	    }
	}
    }
    if (s->pendingData && left < s->maxData &&
	(dword) left + s->pendingData <= 0xffff) {
	SemaphoreHandle sem = s->sendSem;

	s->pendingData = 0;
	s->sendSem = 0;
	ThreadVSem(sem);
    }
    TSocketUnlockList();
    return drop;
}

void _pascal
TSocketHasUrgentData(word connection, byte *urgData)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = connection;
    r.DR_bx = Tcpip.clients.TCI_data.CI_domain;
    r.DR_cx = 1;
    r.DR_dsSi = urgData;
    Notify(&Tcpip.clients.TCI_data, SCO_RECEIVE_URGENT_DATA, &r);
}

/* TSocketDoError: an ICMP error for the connections to the host */
void _pascal
TSocketDoError(word code, dword sndr)
{
    TcpSocket *s;

    TSocketLockList();
    for (s = Tcpip.sockets; s; s = s->next)
	if (s->remoteAddr == sndr && OptrToHandle(s->tcb))
	    TcpError(s, s->tcb, code);
    TSocketUnlockList();
}

/*
 * TSocketTimeoutHandler: every half second: dead connections that have
 * waited long enough go, the others have their TCP timers run.
 */
void _pascal
TSocketTimeoutHandler(void)
{
    TcpSocket *s, *next;
    word *handles, n = 0, i;
    optr *tcbs;

    TSocketLockList();
    for (s = Tcpip.sockets; s; s = next) {
	next = s->next;
	if (s->state == TSS_DEAD && s->destructTime &&
	    --s->destructTime == 0)
	    Destroy(s);
    }
    handles = Alloc((Tcpip.numSockets + 1) * sizeof(word));
    tcbs = Alloc((Tcpip.numSockets + 1) * sizeof(optr));
    if (handles && tcbs)
	for (s = Tcpip.sockets; s; s = s->next)
	    if (OptrToHandle(s->tcb)) {
		handles[n] = s->handle;
		tcbs[n++] = s->tcb;
	    }
    TSocketUnlockList();
    for (i = 0; i < n; i++)
	if (TSocketExists(handles[i]))
	    TcpTimeoutHandler(tcbs[i], handles[i]);
    Free(handles);
    Free(tcbs);
}

/*
 * TSocketResetConnectionsOnLink: the link is gone, the connections that
 * used it (and not to the link's own address) are reset.
 */
void
TSocketResetConnectionsOnLink(word link, word error)
{
    TcpSocket *s;
    word *handles, n = 0, i;

    TSocketLockList();
    handles = Alloc((Tcpip.numSockets + 1) * sizeof(word));
    if (handles)
	for (s = Tcpip.sockets; s; s = s->next)
	    if (s->link == link && s->state != TSS_DEAD &&
		LinkCheckLocalAddr(link, s->remoteAddr))
		handles[n++] = s->handle;
    TSocketUnlockList();
    for (i = 0; i < n; i++) {
	TSocketLockList();
	s = TSocketFindHandleNoLock(handles[i]);
	if (s) {
	    s->state = TSS_CLOSED;
	    if (s->pendingData)
		ThreadVSem(s->sendSem);
	}
	TSocketUnlockList();
	if (s)
	    TcpipSendMsg(MSG_TCPIP_RESET_CONNECTION_ASM, handles[i], error, 0,
			 TRUE);
    }
    Free(handles);
}
