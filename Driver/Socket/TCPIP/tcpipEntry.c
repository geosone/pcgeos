/*
 * tcpipEntry.c -- after tcpipEntry.asm: the interface of the TCP/IP driver:
 * the strategy routine (what the socket library calls), the client strategy
 * (what the link drivers and the socket library call), the driver's thread
 * and its mailbox, the registrations, the reading of resolved addresses.
 *
 * The registers of socketDr.def and socketInt.def are the fields of a
 * DriverRegs (CInclude/Internal/socketDr.h), the carry is the result.
 *
 * Port32: the TCP connection functions (DR_SOCKET_ALLOC_CONNECTION, the
 * connect requests, sending data, the options) do not exist yet: they
 * return SDE_UNSUPPORTED_FUNCTION.
 * Differences from the asm (Port32/ABI.md 13db):
 *  - the driver's thread is a thread with a mailbox, not a process class;
 *    messages with MF_CALL wait for the result on a semaphore of their own,
 *    the half-second timer is the thread's wait timeout;
 *  - the GCN registration of the access point change (the netmask of a
 *    dial-up access point, tcpip.goc's MSG_META_NOTIFY_WITH_DATA_BLOCK) is
 *    left out: the thread is no object.  ip_net_host stays as it was.
 */
#include "tcpipInt.h"

extern word ResolverResolveAddress(const char *addr, word addrSize,
				   word accessId, dword *result);
extern void ResolverStopResolve(const char *addr, word addrSize);

#define RESOLVER_ERROR_COUNT	12
#define SE_LINK_FAILED		26	/* SocketError (socket.goh) */
/* the function the raw IP client calls with the carry set in the asm
 * (tcpipProcTable): a number of its own */
#define DR_TCPIP_SEND_RAW_IP	0x8000

/* ResolverError -> SocketDrError (ResolverToSDETable) */
static const byte ResolverToSDETable[RESOLVER_ERROR_COUNT] = {
    SDE_NO_ERROR, SDE_TEMPORARY_ERROR, SDE_INSUFFICIENT_MEMORY,
    SDE_TEMPORARY_ERROR, SDE_DESTINATION_UNREACHABLE,
    SDE_DESTINATION_UNREACHABLE, SDE_INSUFFICIENT_MEMORY,
    SDE_UNSUPPORTED_FUNCTION, SDE_DESTINATION_UNREACHABLE,
    SDE_DESTINATION_UNREACHABLE, SDE_INTERRUPTED, SDE_LINK_OPEN_FAILED
};

static word
Rd16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static void
Wr16(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

static Boolean
DoNothing(DriverRegs *r)
{
    (void) r;
    return FALSE;
}

/* the semaphores belong to the driver, not to the thread that made them */
static SemaphoreHandle
AllocSem(word value)
{
    SemaphoreHandle sem = ThreadAllocSem(value);

    HandleModifyOwner(sem, GeodeGetCodeProcessHandle());
    return sem;
}

void
TcpipGainAccess(void)
{
    ThreadPSem(Tcpip.taskSem);
}

void
TcpipReleaseAccess(void)
{
    ThreadVSem(Tcpip.taskSem);
}

/*
 * The driver's thread and its mailbox.  A message is a record in a list;
 * a message that is called (MF_CALL) has a semaphore the sender waits on
 * and a result.
 */
typedef struct TcpipMsgRec {
    struct TcpipMsgRec *next;
    word	msg, cx, dx;
    optr	buf;
    word	result;
    SemaphoreHandle done;
} TcpipMsgRec;

Boolean
TcpipOnDriverThread(void)
{
    return Tcpip.driverThread &&
	Tcpip.driverThread == ThreadGetInfo(0, TGIT_THREAD_HANDLE);
}

/* TcpipSendMsg: a message for the driver's thread; call: wait for the
 * result.  Without the thread (nobody registered) it is dropped. */
word
TcpipSendMsg(TcpipMessage msg, word cx, word dx, optr buf, Boolean call)
{
    TcpipMsgRec *m;
    word result;

    if (!Tcpip.driverThread)
	return SDE_UNSUPPORTED_FUNCTION;
    if (call && TcpipOnDriverThread())
	return TcpipProcessMessage(msg, cx, dx, buf);
    m = Alloc(sizeof(*m));
    if (!m)
	return SDE_INSUFFICIENT_MEMORY;
    m->next = NULL;
    m->msg = msg;
    m->cx = cx;
    m->dx = dx;
    m->buf = buf;
    m->result = 0;
    m->done = call ? AllocSem(0) : 0;
    ThreadPSem(Tcpip.mbLock);
    if (Tcpip.mbTail)
	Tcpip.mbTail->next = m;
    else
	Tcpip.mbHead = m;
    Tcpip.mbTail = m;
    ThreadVSem(Tcpip.mbLock);
    ThreadVSem(Tcpip.mbSem);
    if (!call)
	return 0;
    ThreadPSem(m->done);
    ThreadFreeSem(m->done);
    result = m->result;
    Free(m);
    return result;
}

static TcpipMsgRec *
PopMessage(void)
{
    TcpipMsgRec *m;

    ThreadPSem(Tcpip.mbLock);
    m = Tcpip.mbHead;
    if (m) {
	Tcpip.mbHead = m->next;
	if (!Tcpip.mbHead)
	    Tcpip.mbTail = NULL;
    }
    ThreadVSem(Tcpip.mbLock);
    return m;
}

/* the thread: messages, and the timeout message every half second */
word
TcpipThread(word arg)
{
    dword next = TimerGetCount() + TCPIP_TIMEOUT_INTERVAL;
    TcpipMsgRec *m;

    (void) arg;
    while (!Tcpip.mbQuit) {
	dword now = TimerGetCount();
	word wait;

	if ((sdword) (now - next) >= 0) {
	    TcpipProcessMessage(MSG_TCPIP_TIMEOUT_OCCURRED_ASM, 0, 0, 0);
	    next += TCPIP_TIMEOUT_INTERVAL;
	    if ((sdword) (now - next) >= 0)
		next = now + TCPIP_TIMEOUT_INTERVAL;
	    continue;
	}
	wait = (word) (next - now);
	if (ThreadPTimedSem(Tcpip.mbSem, wait) == SE_TIMEOUT)
	    continue;
	m = PopMessage();
	if (!m)
	    continue;
	m->result = TcpipProcessMessage(m->msg, m->cx, m->dx, m->buf);
	if (m->done)
	    ThreadVSem(m->done);
	else
	    Free(m);
    }
    ThreadVSem(Tcpip.exitSem);
    return 0;
}

/* TcpipCreateThread: the driver's thread, once; TRUE: no thread */
Boolean
TcpipCreateThread(void)
{
    if (Tcpip.driverThread)
	return FALSE;
    Tcpip.mbQuit = FALSE;
    Tcpip.mbHead = Tcpip.mbTail = NULL;
    Tcpip.mbLock = AllocSem(1);
    Tcpip.mbSem = AllocSem(0);
    Tcpip.exitSem = AllocSem(0);
    Tcpip.driverThread = ThreadCreate(PRIORITY_UI, 0, TcpipThread,
				      TCPIP_THREAD_STACK_SIZE,
				      GeodeGetCodeProcessHandle());
    if (!Tcpip.driverThread) {
	ThreadFreeSem(Tcpip.mbLock);
	ThreadFreeSem(Tcpip.mbSem);
	ThreadFreeSem(Tcpip.exitSem);
	return TRUE;
    }
    return FALSE;
}

/*
 * TcpipDestroyThread: the connections go, then the thread.  Called with the
 * registration semaphore held; from the thread itself (the last link
 * closed: LinkTableDeleteEntry) the thread ends when the message is done.
 */
void
TcpipDestroyThread(void)
{
    Boolean self = TcpipOnDriverThread();
    TcpipMsgRec *m;

    if (!Tcpip.driverThread)
	return;
    TcpipDhcpStop();
    TcpipSendMsg(MSG_TCPIP_DESTROY_CONNECTIONS_ASM, 0, 0, 0, TRUE);
    Tcpip.mbQuit = TRUE;
    Tcpip.driverThread = 0;
    ThreadVSem(Tcpip.mbSem);
    if (self)
	return;			/* the thread ends, nobody waits for it */
    ThreadPTimedSem(Tcpip.exitSem, 120);
    while ((m = PopMessage()) != NULL) {
	if (m->done)
	    ThreadVSem(m->done);
	else
	    Free(m);
    }
    ThreadFreeSem(Tcpip.mbLock);
    ThreadFreeSem(Tcpip.mbSem);
    ThreadFreeSem(Tcpip.exitSem);
}

/* TcpipDoInit (DR_INIT): TRUE: failed */
static Boolean
TcpipInit(DriverRegs *r)
{
    LinkControlBlock *lcb;
    const DriverInfoStruct *dis;
    GeodeHandle drvr;

    (void) r;
    memset(&Tcpip, 0, sizeof(Tcpip));
    Tcpip.minDgramHdr = TCPIP_DATAGRAM_PACKET_HDR_SIZE;
    Tcpip.inLock = AllocSem(1);
    Tcpip.hugeLMemBlock = HugeLMemCreate(0, MIN_OPTIMAL_BLOCK_SIZE,
					 MAX_OPTIMAL_BLOCK_SIZE);
    if (!Tcpip.hugeLMemBlock || LinkCreateLinkTable()) {
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	goto error;
    }
    Tcpip.regSem = AllocSem(1);
    Tcpip.taskSem = AllocSem(1);
    TSocketCreateSocketList();
    IpInit();
    UdpInit();
    /* the link driver's datagram header adds to ours */
    drvr = LinkLoadLinkDriver();
    if (drvr) {
	dis = GeodeInfoDriver(drvr);
	Tcpip.minDgramHdr += ((const SocketDriverInfoStruct *) dis)->
	    SDIS_minDgramHdr;
	LinkUnloadLinkDriver(drvr);
    }
    TcpipConfigureProtocols();
    (void) lcb;
    return FALSE;
error:
    TcpipStrategy(DR_EXIT, r);
    return TRUE;
}

/* DR_EXIT */
static Boolean
TcpipExit(DriverRegs *r)
{
    (void) r;
    TcpipDestroyInputQueue();
    if (!Tcpip.hugeLMemBlock)
	return FALSE;
    if (Tcpip.numLinks) {
	if (!Tcpip.regStatus)
	    LinkCloseAllLinks();
	EC_WARNING_IF(Tcpip.regStatus, -1);
	EC_WARNING_IF(TSocketGetNumSockets(), -1);
	IpExit();
	if (Tcpip.sockLock)
	    TSocketDestroySocketList();
	ThreadFreeSem(Tcpip.regSem);
	ThreadFreeSem(Tcpip.taskSem);
	LinkTableDestroyTable();
    }
    HugeLMemDestroy(Tcpip.hugeLMemBlock);
    Tcpip.hugeLMemBlock = 0;
    ThreadFreeSem(Tcpip.inLock);
    return FALSE;
}

/* DR_SUSPEND: refused while there are connections; the reason goes to the
 * buffer in DR_farPtr */
static Boolean
TcpipSuspend(DriverRegs *r)
{
    if (!TSocketGetNumSockets())
	return FALSE;
    strcpy(r->DR_farPtr, TCPIP_REFUSE_SUSPEND_STRING);
    return TRUE;
}

/* the bit of the client of this type */
static word
ClientMask(word type)
{
    return (word) (1 << type);
}

static ClientInfo *
ClientOf(word mask)
{
    return mask == RS_DATA ? &Tcpip.clients.TCI_data :
	mask == RS_LINK ? &Tcpip.clients.TCI_link :
	&Tcpip.clients.TCI_rawIp;
}

/* DR_SOCKET_REGISTER: bx domain handle, dsSi domain name, farPtr client
 * strategy, cl type; returns bx = client handle (the mask), cx = header
 * sizes */
static Boolean
TcpipRegister(DriverRegs *r)
{
    word type = (byte) r->DR_cx, mask;
    ClientInfo *ci;

    if (TcpipCreateThread()) {
	r->DR_ax = SDE_INSUFFICIENT_MEMORY;
	return TRUE;
    }
    mask = ClientMask(type);
    ThreadPSem(Tcpip.regSem);
    if (Tcpip.regStatus & mask) {
	ThreadVSem(Tcpip.regSem);
	r->DR_ax = SDE_MEDIUM_BUSY;
	return TRUE;
    }
    Tcpip.regStatus |= mask;
    ci = ClientOf(mask);
    ci->CI_domain = (word) r->DR_bx;
    ci->CI_entry = (SocketClientStrategy *) r->DR_farPtr;
    ThreadVSem(Tcpip.regSem);
    r->DR_bx = mask;
    r->DR_cx = (TCPIP_SEQUENCED_PACKET_HDR_SIZE << 8) | Tcpip.minDgramHdr;
    return FALSE;
}

/* DR_SOCKET_UNREGISTER: bx client handle; returns bx = domain handle */
static Boolean
TcpipUnregister(DriverRegs *r)
{
    word mask = (word) r->DR_bx;
    ClientInfo *ci = ClientOf(mask);

    ThreadPSem(Tcpip.regSem);
    EC_ERROR_IF(!(Tcpip.regStatus & mask), -1);
    if (mask != RS_RAW_IP) {
	/* no connection of the domain may be left */
	word type = mask == RS_DATA ? SDT_DATA : SDT_LINK;

	if (TSocketFindSocketOfDomain(type)) {
	    ThreadVSem(Tcpip.regSem);
	    return TRUE;
	}
    }
    Tcpip.regStatus &= ~mask;
    if (!Tcpip.regStatus)
	TcpipDestroyThread();
    r->DR_bx = ci->CI_domain;
    ThreadVSem(Tcpip.regSem);
    return FALSE;
}

/*
 * The address of a datagram (what the library has: link size, link address,
 * IP address): checked for a link, sent through the driver's thread.  The
 * buffer is freed when it cannot be sent.
 */
static Boolean
TcpipSendDatagramCommon(DriverRegs *r, TcpipMessage msg)
{
    word mask = (word) r->DR_bx;
    optr buffer = ConstructOptr(r->DR_dx, r->DR_bp);
    const byte *addr = r->DR_dsSi;
    MbufHeader *h;
    Boolean openLink, failed;
    word link, error;

    HugeLMemLock(OptrToHandle(buffer));
    h = LMemDeref(buffer);
    openLink = (h->MH_flags & PF_OPEN_LINK) != 0;
    HugeLMemUnlock(OptrToHandle(buffer));
    (void) mask;
    if (openLink)
	failed = LinkOpenConnection(addr, TCP_LINK_OPEN_WAIT_TIME, &link);
    else
	failed = LinkCheckOpen(addr, &link);
    if (failed) {
	HugeLMemFree(buffer);
	r->DR_ax = link;
	return TRUE;
    }
    error = TcpipSendMsg(msg, link, 0, buffer, TRUE);
    r->DR_ax = error;
    return error != 0;
}

static Boolean
TcpipSendDatagram(DriverRegs *r)
{
    return TcpipSendDatagramCommon(r, MSG_TCPIP_SEND_DATAGRAM_ASM);
}

/* SendRawIp: the client's strategy function 0 of the "tcpipProcTable" */
static Boolean
TcpipSendRawIp(DriverRegs *r)
{
    return TcpipSendDatagramCommon(r, MSG_TCPIP_SEND_RAW_IP_ASM);
}

/* the address of an address block: the IP address of the part after the
 * link address, or 0 */
static Boolean
TcpipGetMediaList(DriverRegs *r)
{
    static const word media[] = { GMID_SERIAL_CABLE, GMID_DATA_MODEM };
    word i;

    for (i = 0; i < sizeof(media) / sizeof(media[0]); i++) {
	MediumType *m = ChunkArrayAppend(ConstructOptr(r->DR_dx, r->DR_si),
					 sizeof(MediumType));

	if (!m)
	    return TRUE;
	m->MET_manuf = MANUFACTURER_ID_GEOWORKS;
	m->MET_id = media[i];
    }
    return FALSE;
}

/* SGIT_LOCAL_ADDR: the address of the main link (no connection) */
static Boolean
TcpipGetLocalAddr(DriverRegs *r)
{
    byte *buf = r->DR_farPtr;
    word room = (word) r->DR_dx;

    r->DR_ax = IP_ADDR_SIZE;
    if (room < IP_ADDR_SIZE)
	return FALSE;
    if (r->DR_cx)
	return TSocketGetAddr(r, TRUE);
    {
	LinkControlBlock *lcb = LinkTableGetEntry(MAIN_LINK_DOMAIN_HANDLE);
	dword addr = lcb->LCB_localAddr;
	Boolean open = lcb->LCB_state == LS_OPEN;

	LinkTableUnlock();
	memcpy(buf, &addr, IP_ADDR_SIZE);
	return !open;
    }
}

static Boolean
TcpipGetRemoteAddr(DriverRegs *r)
{
    r->DR_ax = IP_ADDR_SIZE;
    if ((word) r->DR_dx < IP_ADDR_SIZE)
	return FALSE;
    return TSocketGetAddr(r, FALSE);
}

static Boolean
TcpipGetMediumConnection(DriverRegs *r)
{
    word link, size;

    if (LinkGetMediumAndUnitConnection(r->DR_farPtr, r->DR_dsSi,
				       (word) r->DR_cx, &link, &size))
	return TRUE;
    r->DR_cx = size;
    return FALSE;
}

static Boolean
TcpipGetMediumLocalAddr(DriverRegs *r)
{
    DriverRegs in;
    Boolean failed;

    memset(&in, 0, sizeof(in));
    in.DR_farPtr = r->DR_dsSi;
    in.DR_dx = r->DR_cx;
    failed = TcpipGetLocalAddr(&in);
    r->DR_cx = in.DR_ax;
    return failed;
}

static Boolean
TcpipGetInfo(DriverRegs *r)
{
    switch ((word) r->DR_ax) {
    case SGIT_MEDIA_LIST:
	return TcpipGetMediaList(r);
    case SGIT_MEDIUM_AND_UNIT:
	return LinkGetMediumAndUnit(r);
    case SGIT_ADDR_CTRL:
	return TcpipGetAddrCtrl(r);
    case SGIT_ADDR_SIZE:
	r->DR_ax = IP_ADDR_SIZE;
	return FALSE;
    case SGIT_LOCAL_ADDR:
	return TcpipGetLocalAddr(r);
    case SGIT_REMOTE_ADDR:
	return TcpipGetRemoteAddr(r);
    case SGIT_MEDIUM_CONNECTION:
	return TcpipGetMediumConnection(r);
    case SGIT_MEDIUM_LOCAL_ADDR:
	return TcpipGetMediumLocalAddr(r);
    }
    return TRUE;			/* SGIT_MTU, SGIT_PREF_CTRL: none */
}

/* the digits and letters of a name: is it an address (0), or a name? */
static Boolean
IsDigit(byte c)
{
    return c >= '0' && c <= '9';
}

static Boolean
IsAlpha(byte c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/* TcpipCheckValidIPAddr: an address (network order) a host can have */
Boolean
TcpipCheckValidIPAddr(dword addr)
{
    static const dword mask[] = { 0x80ffffff, 0xc000ffff, 0xc00000ff,
				  0xe0000000 };
    static const dword result[] = { 0x00ffffff, 0x8000ffff, 0xc00000ff,
				    0xe0000000 };
    dword host = NetworkToHostDWord(addr);
    int i;

    if (host == 0 || ~host == 0)
	return TRUE;
    for (i = 3; i >= 0; i--)
	if ((host & mask[i]) == result[i])
	    return TRUE;
    return FALSE;
}

/*
 * TcpipResolveIPAddr: a dotted decimal address or a name (the resolver);
 * the address in network order.  TRUE: *error is the SDE_ error.
 */
Boolean
TcpipResolveIPAddr(const byte *name, word nameSize, dword *addr, word *error)
{
    word n, reErr;

    if (nameSize && IsDigit(name[0])) {
	dword a = IPParseDecimalAddr((char *) name, nameSize);

	if (a && !TcpipCheckValidIPAddr(a)) {
	    *addr = a;
	    return FALSE;
	}
	/* not an address: a name that starts with a digit has a letter */
	for (n = 0; n < nameSize && !IsAlpha(name[n]); n++)
	    ;
	if (n == nameSize) {
	    *error = SDE_INVALID_ADDR;
	    return TRUE;
	}
    }
    reErr = ResolverResolveAddress((const char *) name, nameSize, 0, addr);
    if (!reErr) {
	if (!TcpipCheckValidIPAddr(*addr))
	    return FALSE;
	reErr = RESOLVER_ERROR_COUNT;	/* an address that is no host */
    }
    *error = reErr < RESOLVER_ERROR_COUNT ? ResolverToSDETable[reErr] :
	SDE_DESTINATION_UNREACHABLE;
    return TRUE;
}

/* the default address (nothing given): the client address of a link that
 * is open, the server's otherwise */
static dword
TcpipGetDefaultIPAddr(void)
{
    LinkControlBlock *lcb = LinkTableGetEntry(MAIN_LINK_DOMAIN_HANDLE);
    dword addr = DEFAULT_SERVER_IP_ADDR;

    if (lcb->LCB_state == LS_OPEN &&
	lcb->LCB_localAddr != DEFAULT_CLIENT_IP_ADDR)
	addr = DEFAULT_CLIENT_IP_ADDR;
    LinkTableUnlock();
    return addr;
}

/*
 * DR_SOCKET_RESOLVE_ADDR: the address the library has (link size, link
 * address, a name or a dotted address) becomes the form the driver sends
 * to (link size, resolved link address, IP address); cx is the size of
 * that.  ax is the size of the buffer at DR_esDi.
 */
static Boolean
TcpipResolveAddr(DriverRegs *r)
{
    const byte *src = r->DR_dsSi;
    byte *dst = r->DR_esDi;
    word bufSize = (word) r->DR_ax, total = (word) r->DR_cx, linkSize;
    word room, resolved, nameSize, error;
    dword addr;

    if (bufSize < IP_ADDR_SIZE + 2) {
	r->DR_cx = Rd16(src) + IP_ADDR_SIZE + 2;
	return FALSE;
    }
    linkSize = Rd16(src);
    room = bufSize - (IP_ADDR_SIZE + 2);
    resolved = 0;
    if (linkSize) {
	if (LinkResolveLinkAddr(src + 2, linkSize, dst + 2, room, &error)) {
	    r->DR_ax = error;
	    return TRUE;
	}
	resolved = error;		/* the size of the resolved address */
	if (resolved > room) {
	    r->DR_cx = resolved + IP_ADDR_SIZE + 2;
	    return FALSE;
	}
    }
    Wr16(dst, resolved);
    nameSize = total - 2 - linkSize;
    if (nameSize) {
	if (TcpipResolveIPAddr(src + 2 + linkSize, nameSize, &addr, &error)) {
	    r->DR_ax = error;
	    return TRUE;
	}
    } else
	addr = TcpipGetDefaultIPAddr();
    memcpy(dst + 2 + resolved, &addr, IP_ADDR_SIZE);
    r->DR_cx = resolved + IP_ADDR_SIZE + 2;
    return FALSE;
}

/* DR_SOCKET_STOP_RESOLVE: the query of a name is interrupted */
static Boolean
TcpipStopResolve(DriverRegs *r)
{
    const byte *src = r->DR_dsSi;
    word total = (word) r->DR_cx, linkSize = Rd16(src);
    word nameSize = total - 2 - linkSize;

    if (linkSize)
	LinkStopLinkResolve(src + 2, linkSize);
    if (nameSize && !IsDigit(src[2 + linkSize]))
	ResolverStopResolve((const char *) (src + 2 + linkSize), nameSize);
    return FALSE;
}

/*
 * DR_SOCKET_CLOSE_MEDIUM: the link over the medium (farPtr), by force
 * (ax) if it is in use.  TRUE: the link is in use.
 */
static Boolean
TcpipCloseMedium(DriverRegs *r)
{
    LinkControlBlock *lcb;
    DriverRegs in;
    DriverStrategy *strategy;
    GeodeHandle drvr;
    word link, size, clientHan, connection;
    byte state;
    byte buf[8];
    Boolean busy;

    TcpipGainAccess();
    if (LinkGetMediumAndUnitConnection(r->DR_farPtr, buf, sizeof(buf),
				       &link, &size)) {
	TcpipReleaseAccess();
	return FALSE;
    }
    lcb = LinkTableGetEntry(link);
    busy = (lcb->LCB_options & LO_ALWAYS_BUSY) != 0;
    LinkTableUnlock();
    if (busy || TSocketCheckLinkBusy(link)) {
	if (!r->DR_ax) {
	    TcpipReleaseAccess();
	    return TRUE;
	}
	TSocketResetConnectionsOnLink(link, SDE_CONNECTION_RESET);
    }
    lcb = LinkTableGetEntry(link);
    connection = lcb->LCB_connection;
    lcb->LCB_options &= ~LO_ALWAYS_BUSY;
    state = lcb->LCB_state;
    strategy = lcb->LCB_strategy;
    if (state == LS_CLOSING) {
	LinkTableUnlock();
	TcpipReleaseAccess();
	return FALSE;
    }
    if (state == LS_OPENING) {
	lcb->LCB_state = LS_CLOSING;
	lcb->LCB_error = SDE_INTERRUPTED;
	LinkTableUnlock();
	LinkSendNotification(TSNT_CLOSING);
	memset(&in, 0, sizeof(in));
	in.DR_bx = connection;
	strategy(DR_SOCKET_STOP_LINK_CONNECT, &in);
	TcpipReleaseAccess();
	return TRUE;
    }
    lcb->LCB_state = LS_CLOSED;
    clientHan = lcb->LCB_clientHan;
    drvr = lcb->LCB_drvr;
    lcb->LCB_drvr = 0;
    LinkTableUnlock();
    LinkSendNotification(TSNT_CLOSED);
    if (drvr) {
	memset(&in, 0, sizeof(in));
	if (state != LS_CLOSED) {
	    in.DR_bx = connection;
	    in.DR_ax = SCT_FULL;
	    strategy(DR_SOCKET_DISCONNECT_REQUEST, &in);
	}
	memset(&in, 0, sizeof(in));
	in.DR_bx = clientHan;
	strategy(DR_SOCKET_UNREGISTER, &in);
	GeodeFreeDriver(drvr);
	if (link != MAIN_LINK_DOMAIN_HANDLE) {
	    LinkRemoveEntry(link);
	}
    }
    TcpipReleaseAccess();
    return FALSE;
}

/* DR_SOCKET_MEDIUM_CONNECT_REQUEST: the link for the address is opened */
static Boolean
TcpipMediumConnectRequest(DriverRegs *r)
{
    word link;
    const byte *addr = r->DR_dsSi;

    if (LinkOpenConnection(addr, (word) r->DR_cx, &link)) {
	r->DR_ax = link;
	return TRUE;
    }
    r->DR_ax = SDE_NO_ERROR;
    return FALSE;
}

/* DR_SOCKET_SET_MEDIUM_OPTION: MOT_ALWAYS_BUSY of the link of the medium */
static Boolean
TcpipSetMediumOption(DriverRegs *r)
{
    word link, size;
    byte buf[8];
    LinkControlBlock *lcb;

    if ((word) r->DR_ax != MOT_ALWAYS_BUSY)
	return FALSE;
    if (LinkGetMediumAndUnitConnection(r->DR_dsSi, buf, sizeof(buf), &link,
				       &size))
	return FALSE;
    lcb = LinkTableGetEntry(link);
    if (r->DR_cx)
	lcb->LCB_options |= LO_ALWAYS_BUSY;
    else
	lcb->LCB_options &= ~LO_ALWAYS_BUSY;
    LinkTableUnlock();
    return FALSE;
}

/* DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS: the main link's driver says */
static Boolean
TcpipResolveLinkLevelAddress(DriverRegs *r)
{
    LinkControlBlock *lcb = LinkTableGetEntry(MAIN_LINK_DOMAIN_HANDLE);
    DriverStrategy *strategy = lcb->LCB_strategy;
    byte state = lcb->LCB_state;

    LinkTableUnlock();
    if (state != LS_OPEN) {
	r->DR_ax = SE_LINK_FAILED;
	return TRUE;
    }
    return strategy(DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS, r);
}

/*
 * The TCP connections of the driver's interface.  The thread that calls
 * has the access (TcpipGainAccess) when it changes a connection that the
 * driver's thread works on; the work itself goes to the driver's thread
 * as a message.
 */

/* the IP address in an address block: [word linkSize][link address][IP] */
static dword
BlockIpAddr(const byte *addr)
{
    dword ip;

    memcpy(&ip, addr + 2 + Rd16(addr), sizeof(ip));
    return ip;
}

/* DR_SOCKET_ALLOC_CONNECTION: the handle of a new connection */
static Boolean
TcpipAllocConnection(DriverRegs *r)
{
    word result;

    if (TSocketCreateConnection(&result)) {
	r->DR_ax = result;
	return TRUE;
    }
    r->DR_ax = result;
    return FALSE;
}

/*
 * DR_SOCKET_DATA_CONNECT_REQUEST: bx connection, dsSi address block, cx
 * timeout, dx remote port, bp local port.  The connection is opened by the
 * driver's thread (SYN); the client hears when it is established
 * (SCO_CONNECT_CONFIRMED) or not (SCO_CONNECT_FAILED).
 */
static Boolean
TcpipDataConnectRequest(DriverRegs *r)
{
    word connection = (word) r->DR_bx, timeout = (word) r->DR_cx;
    word rport = (word) r->DR_dx, lport = (word) r->DR_bp;
    const byte *addr = r->DR_dsSi;
    TcpSocket *s;
    word error, link;
    dword ip;
    byte state;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    s->state = TSS_CONNECTING;
    error = s->error;
    state = s->state;
    TSocketUnlockList();
    (void) state;
    if (error == SDE_INTERRUPTED) {
	r->DR_ax = SDE_INTERRUPTED;
	goto errorDestroy;
    }
    ip = BlockIpAddr(addr);
    if (TSocketFindDuplicate(ip, lport, rport)) {
	r->DR_ax = SDE_CONNECTION_EXISTS;
	goto errorDestroy;
    }
    if (LinkOpenConnection(addr, timeout, &link)) {
	r->DR_ax = link;
	goto errorDestroy;
    }
    if (TSocketStoreConnectionInfo(link, connection, ip, rport, lport,
				   &error)) {
	r->DR_ax = error;
	goto errorDestroy;
    }
    TcpipSendMsg(MSG_TCPIP_OPEN_CONNECTION_ASM, connection, 0, 0, FALSE);
    return FALSE;
errorDestroy:
    TSocketDestroyConnection(connection);
    return TRUE;
}

/* DR_SOCKET_LINK_CONNECT_REQUEST: a connection to the well known port;
 * the loopback net is no link */
static Boolean
TcpipLinkConnectRequest(DriverRegs *r)
{
    const byte *addr = r->DR_dsSi;
    word connection = (word) r->DR_bx, found;
    dword ip = BlockIpAddr(addr);

    if (((byte *) &ip)[0] == LOOPBACK_NET) {
	TSocketDestroyConnection(connection);
	r->DR_ax = SDE_INVALID_ADDR_FOR_LINK;
	return TRUE;
    }
    r->DR_dx = r->DR_bp = GEOS_WELL_KNOWN_TCP_PORT;
    if (!TcpipDataConnectRequest(r))
	return FALSE;
    if (r->DR_ax == SDE_CONNECTION_EXISTS &&
	!TSocketFindOpenConnection(ip, GEOS_WELL_KNOWN_TCP_PORT,
				   GEOS_WELL_KNOWN_TCP_PORT, &found))
	r->DR_ax = SDE_TEMPORARY_ERROR;
    return TRUE;
}

/* DR_SOCKET_STOP_DATA_CONNECT: bx connection; the connect that waits is
 * interrupted (the connection is reset) */
static Boolean
TcpipStopDataConnect(DriverRegs *r)
{
    word connection = (word) r->DR_bx;
    TcpSocket *s;
    byte state;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    s->error = SDE_INTERRUPTED;
    state = s->state;
    TSocketUnlockList();
    if (state == TSS_NEW || state >= TSS_CLOSED)
	return FALSE;
    TcpipSendMsg(MSG_TCPIP_RESET_CONNECTION_ASM, connection,
		 SDE_INTERRUPTED, 0, FALSE);
    return FALSE;
}

/*
 * DR_SOCKET_DISCONNECT_REQUEST: ax SocketCloseType, bx connection.  A full
 * close waits until the connection is closed.
 */
static Boolean
TcpipDisconnectRequest(DriverRegs *r)
{
    word closeType = (word) r->DR_ax, connection = (word) r->DR_bx;
    TcpSocket *s;
    SemaphoreHandle sem = 0;

    TcpipGainAccess();
    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	TcpipReleaseAccess();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    if (s->state != TSS_OPEN) {
	TSocketUnlockList();
	TcpipReleaseAccess();
	return FALSE;
    }
    s->state = TSS_DISCONNECTING;
    if (s->pendingData)
	ThreadVSem(s->sendSem);
    if (closeType != SCT_HALF) {
	s->waiter = TCPIP_WAITER_EXISTS;
	sem = s->sem;
    }
    TSocketUnlockList();
    TcpipSendMsg(MSG_TCPIP_CLOSE_CONNECTION_ASM, connection, 0, 0, FALSE);
    TcpipReleaseAccess();
    if (closeType != SCT_HALF)
	ThreadPSem(sem);
    return FALSE;
}

/*
 * The thread that sends waits for room in the output queue: it is woken
 * when acked data made room, or the connection went, or the send is
 * stopped.  TRUE: the data is not queued (the error is in *error).
 */
static Boolean
TcpipQueueSendDataRequest(word connection, word timeout, word size, optr buf,
			  word *error)
{
    TcpSocket *s;
    SemaphoreHandle sem;
    word waitResult, result;
    Boolean failed = FALSE;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s || s->state != TSS_OPEN) {
	TSocketUnlockList();
	*error = SDE_CONNECTION_RESET;
	return TRUE;
    }
    s->pendingData = size;
    sem = ThreadAllocSem(0);
    HandleModifyOwner(sem, GeodeGetCodeProcessHandle());
    s->sendSem = sem;
    TSocketUnlockList();
    TcpipReleaseAccess();
    waitResult = ThreadPTimedSem(sem, timeout);
    TcpipGainAccess();
    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	*error = SDE_CONNECTION_RESET;
	failed = TRUE;
    } else if (waitResult == SE_TIMEOUT) {
	*error = SDE_CONNECTION_TIMEOUT;
	failed = TRUE;
    } else if (s->error == SDE_INTERRUPTED) {
	*error = SDE_INTERRUPTED;
	failed = TRUE;
    } else if (s->state != TSS_OPEN) {
	*error = SDE_CONNECTION_RESET_BY_PEER;
	failed = TRUE;
    }
    if (s && failed) {
	s->pendingData = 0;
	s->sendSem = 0;
    }
    TSocketUnlockList();
    ThreadFreeSem(sem);
    if (failed)
	return TRUE;
    result = TSocketNewOutputData(connection, size, buf);
    *error = result == NEW_OUTPUT_FULL ? SDE_NO_ERROR : result;
    return result != SDE_NO_ERROR;
}

/*
 * DR_SOCKET_SEND_DATA: bx connection, ax timeout, cx size, si
 * SocketSendMode, dx:bp the buffer.  The buffer is queued (the call waits
 * for room) and the driver's thread sends it.
 */
static Boolean
TcpipSendData(DriverRegs *r)
{
    word connection = (word) r->DR_bx, timeout = (word) r->DR_ax;
    word size = (word) r->DR_cx, mode = (word) r->DR_si, error = 0;
    optr buf = ConstructOptr(r->DR_dx, r->DR_bp);
    Boolean failed = FALSE;

    TcpipGainAccess();
    if (!size) {
	HugeLMemFree(buf);
	TcpipReleaseAccess();
	return FALSE;
    }
    error = TSocketNewOutputData(connection, size, buf);
    if (error == NEW_OUTPUT_FULL) {
	if (!timeout) {
	    error = SDE_NO_ERROR;
	    failed = TRUE;
	} else
	    failed = TcpipQueueSendDataRequest(connection, timeout, size, buf,
					       &error);
    } else if (error != SDE_NO_ERROR)
	failed = TRUE;
    if (!failed) {
	error = TcpipSendMsg(MSG_TCPIP_SEND_DATA_ASM, connection, mode, 0,
			     TRUE);
	failed = error != SDE_NO_ERROR;
    } else
	HugeLMemFree(buf);
    TcpipReleaseAccess();
    r->DR_ax = error;
    return failed;
}

/* DR_SOCKET_STOP_SEND_DATA: bx connection; the send that waits for room
 * is interrupted */
static Boolean
TcpipStopSendData(DriverRegs *r)
{
    TcpSocket *s;

    TcpipGainAccess();
    TSocketLockList();
    s = TSocketFindHandleNoLock((word) r->DR_bx);
    if (!s) {
	TSocketUnlockList();
	TcpipReleaseAccess();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    if (s->pendingData) {
	s->error = SDE_INTERRUPTED;
	ThreadVSem(s->sendSem);
    }
    TSocketUnlockList();
    TcpipReleaseAccess();
    return FALSE;
}

/* the connection is dropped on the driver's thread (reset): ax connection */
static void
ResetOnThread(word connection)
{
    TcpSocket *s;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	return;
    }
    s->waiter = TCPIP_WAITER_EXISTS;
    s->state = TSS_CLOSED;
    if (s->pendingData)
	ThreadVSem(s->sendSem);
    TSocketUnlockList();
    TcpipSendMsg(MSG_TCPIP_RESET_CONNECTION_ASM, connection,
		 SDE_CONNECTION_RESET, 0, TRUE);
}

/* DR_SOCKET_RESET_REQUEST: ax connection */
static Boolean
TcpipResetRequest(DriverRegs *r)
{
    word connection = (word) r->DR_ax;

    if (!TSocketExists(connection))
	return FALSE;
    TcpipGainAccess();
    ResetOnThread(connection);
    TcpipReleaseAccess();
    return FALSE;
}

/*
 * DR_SOCKET_ATTACH: ax connection, cx timeout; the connection that was
 * requested is accepted (SYN and ACK go out) and the call waits until it
 * is established.
 */
static Boolean
TcpipAttach(DriverRegs *r)
{
    word connection = (word) r->DR_ax, timeout = (word) r->DR_cx, result;
    SemaphoreHandle sem;

    if (!TSocketSetStateAndGetSem(connection, TSS_CONNECTING, &sem)) {
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    TcpipSendMsg(MSG_TCPIP_ACCEPT_CONNECTION_ASM, connection, 0, 0, FALSE);
    result = ThreadPTimedSem(sem, timeout);
    if (TSocketCheckIfConnected(connection, result == SE_TIMEOUT)) {
	word e = TSocketGetError(connection);

	r->DR_ax = result == SE_TIMEOUT ? SDE_CONNECTION_TIMEOUT :
	    (e ? e : SDE_CONNECTION_RESET);
	return TRUE;
    }
    return FALSE;
}

/* DR_SOCKET_REJECT: ax connection; the request is refused (RST) */
static Boolean
TcpipReject(DriverRegs *r)
{
    TcpSocket *s;
    word connection = (word) r->DR_ax;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (!s) {
	TSocketUnlockList();
	r->DR_ax = SDE_INVALID_CONNECTION_HANDLE;
	return TRUE;
    }
    s->waiter = TCPIP_WAITER_EXISTS;
    s->state = TSS_DEAD;
    TSocketUnlockList();
    TcpipSendMsg(MSG_TCPIP_RESET_CONNECTION_ASM, connection,
		 SDE_CONNECTION_RESET, 0, TRUE);
    return FALSE;
}

/* DR_SOCKET_SET_OPTION: ax SocketOptionType, bx connection, cx value */
static Boolean
TcpipSetOption(DriverRegs *r)
{
    word type = (word) r->DR_ax, connection = (word) r->DR_bx;
    word value = (word) r->DR_cx;
    TcpSocket *s;

    TSocketLockList();
    s = TSocketFindHandleNoLock(connection);
    if (s && type == SOT_SEND_BUF)
	s->maxData = value;
    TSocketUnlockList();
    if (s && type != SOT_SEND_BUF)
	TcpSetOption(connection, type, value);
    return FALSE;
}

/* DR_SOCKET_GET_OPTION: ax type, bx connection; the value in cx */
static Boolean
TcpipGetOption(DriverRegs *r)
{
    word type = (word) r->DR_ax;

    r->DR_cx = 0;
    if (type != SOT_RECV_BUF && type != SOT_SEND_BUF &&
	TSocketExists((word) r->DR_bx))
	r->DR_cx = TcpGetOption((word) r->DR_bx, type);
    return FALSE;
}

/* the strategy routine of the driver */
Boolean
TcpipStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:			return TcpipInit(r);
    case DR_EXIT:			return TcpipExit(r);
    case DR_SUSPEND:			return TcpipSuspend(r);
    case DR_UNSUSPEND:			return DoNothing(r);
    case DR_SOCKET_REGISTER:		return TcpipRegister(r);
    case DR_SOCKET_UNREGISTER:		return TcpipUnregister(r);
    case DR_SOCKET_ALLOC_CONNECTION:	return TcpipAllocConnection(r);
    case DR_SOCKET_LINK_CONNECT_REQUEST: return TcpipLinkConnectRequest(r);
    case DR_SOCKET_DATA_CONNECT_REQUEST: return TcpipDataConnectRequest(r);
    case DR_SOCKET_STOP_DATA_CONNECT:	return TcpipStopDataConnect(r);
    case DR_SOCKET_DISCONNECT_REQUEST:	return TcpipDisconnectRequest(r);
    case DR_SOCKET_SEND_DATA:		return TcpipSendData(r);
    case DR_SOCKET_STOP_SEND_DATA:	return TcpipStopSendData(r);
    case DR_SOCKET_RESET_REQUEST:	return TcpipResetRequest(r);
    case DR_SOCKET_ATTACH:		return TcpipAttach(r);
    case DR_SOCKET_REJECT:		return TcpipReject(r);
    case DR_SOCKET_SEND_DATAGRAM:	return TcpipSendDatagram(r);
    case DR_SOCKET_GET_INFO:		return TcpipGetInfo(r);
    case DR_SOCKET_SET_OPTION:		return TcpipSetOption(r);
    case DR_SOCKET_GET_OPTION:		return TcpipGetOption(r);
    case DR_SOCKET_RESOLVE_ADDR:	return TcpipResolveAddr(r);
    case DR_SOCKET_STOP_RESOLVE:	return TcpipStopResolve(r);
    case DR_SOCKET_CLOSE_MEDIUM:	return TcpipCloseMedium(r);
    case DR_SOCKET_MEDIUM_CONNECT_REQUEST:
					return TcpipMediumConnectRequest(r);
    case DR_SOCKET_MEDIUM_ACTIVATED:	return DoNothing(r);
    case DR_SOCKET_SET_MEDIUM_OPTION:	return TcpipSetMediumOption(r);
    case DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS:
				return TcpipResolveLinkLevelAddress(r);
    case DR_TCPIP_SEND_RAW_IP:		return TcpipSendRawIp(r);
    }
    r->DR_ax = SDE_UNSUPPORTED_FUNCTION;
    return TRUE;
}

/*
 * The client strategy: what the socket library and the link drivers call.
 */

/* SCO_ADD_DOMAIN (a link driver registers as a domain): ax client handle,
 * ch/cl header sizes, dsSi domain name, esDi the driver's strategy, bp its
 * handle; returns bx = domain handle */
static Boolean
TcpipAddDomain(DriverRegs *r)
{
    byte ch = (byte) (r->DR_cx >> 8), cl = (byte) r->DR_cx;
    GeodeHandle drvr = (GeodeHandle) r->DR_bp;

    if (TcpipCreateThread())
	return TRUE;
    GeodeAddReference(drvr);
    if (TcpipCheckLinkIsMain((const char *) r->DR_dsSi, drvr,
			     (word) r->DR_ax, cl > ch ? cl : ch,
			     (DriverStrategy *) r->DR_esDi)) {
	r->DR_bx = LinkTableAddEntry((DriverStrategy *) r->DR_esDi,
				     cl > ch ? cl : ch, (word) r->DR_ax,
				     drvr);
	return FALSE;
    }
    r->DR_bx = MAIN_LINK_DOMAIN_HANDLE;
    return FALSE;
}

/*
 * TcpipCheckLinkIsMain: the domain of a link driver that registers is the
 * main link when its name is the [tcpip] linkDomain; then the main link's
 * entry gets the driver.  TRUE when it is not the main link.
 */
Boolean
TcpipCheckLinkIsMain(const char *domain, GeodeHandle drvr, word clientHan,
		     word minHdr, DriverStrategy *strategy)
{
    char name[64];
    word size;
    LinkControlBlock *lcb;

    if (InitFileReadStringBuffer(TCPIP_CATEGORY, TCPIP_LINK_DOMAIN_KEY, name,
				 IFCC_INTACT | sizeof(name), &size))
	return TRUE;
    if (LocalCmpStringsNoCase(domain, name, 0))
	return TRUE;
    lcb = LinkTableGetEntry(MAIN_LINK_DOMAIN_HANDLE);
    EC_ERROR_IF(lcb->LCB_drvr, -1);
    lcb->LCB_drvr = drvr;
    lcb->LCB_clientHan = clientHan;
    lcb->LCB_minHdr = (byte) minHdr;
    lcb->LCB_strategy = strategy;
    LinkTableUnlock();
    return FALSE;
}

/* SCO_LINK_OPENED (an incoming link) and SCO_CONNECT_CONFIRMED (the main
 * link is open): ax connection, bx domain, cx address size, dsSi address */
static Boolean
TcpipLinkOpened(word operation, DriverRegs *r)
{
    LinkControlBlock *lcb;
    DriverRegs in;
    word domain = (word) r->DR_bx, connection = (word) r->DR_ax;
    DriverStrategy *strategy;

    TcpipGainAccess();
    lcb = LinkTableGetEntry(domain);
    strategy = lcb->LCB_strategy;
    memset(&in, 0, sizeof(in));
    in.DR_ax = SGIT_MTU;
    lcb->LCB_mtu = strategy(DR_SOCKET_GET_INFO, &in) ? DEFAULT_LINK_MTU :
	(word) in.DR_ax;
    if (operation == SCO_LINK_OPENED) {
	EC_ERROR_IF((word) r->DR_cx != IP_ADDR_SIZE, -1);
	lcb->LCB_connection = connection;
	memcpy(&lcb->LCB_localAddr, r->DR_dsSi, IP_ADDR_SIZE);
	LinkTableUnlock();
	LinkSendNotification(TSNT_OPEN);
	TcpipReleaseAccess();
	return FALSE;
    }
    EC_ERROR_IF(connection != lcb->LCB_connection, -1);
    LinkTableUnlock();
    memset(&in, 0, sizeof(in));
    in.DR_ax = SGIT_LOCAL_ADDR;
    in.DR_cx = connection;
    in.DR_dx = IP_ADDR_SIZE;
    {
	dword local = 0;

	in.DR_farPtr = &local;
	if (strategy(DR_SOCKET_GET_INFO, &in))
	    local = 0;
	lcb = LinkTableGetEntry(domain);
	lcb->LCB_localAddr = local;
	if (!local) {
	    /* no address from the link: DHCP gets one */
	    Tcpip.dhcpStrategy = lcb->LCB_strategy;
	    LinkTableUnlock();
	    TcpipStartDhcp(connection, domain);
	    TcpipReleaseAccess();
	    return FALSE;
	}
    }
    EC_ERROR_IF(!lcb->LCB_semCount, -1);
    lcb->LCB_state = LS_OPEN;
    {
	word n = lcb->LCB_semCount;
	SemaphoreHandle sem = lcb->LCB_sem;

	for (; n; n--)
	    ThreadVSem(sem);
	lcb->LCB_semCount = 0;
    }
    LinkTableUnlock();
    LinkSendNotification(TSNT_OPEN);
    TcpipReleaseAccess();
    return FALSE;
}

/* SCO_LINK_CLOSED and SCO_CONNECT_FAILED: ax connection, bx domain,
 * dx the error */
static Boolean
TcpipLinkClosed(word operation, DriverRegs *r)
{
    LinkControlBlock *lcb;
    word domain = (word) r->DR_bx, error = (word) r->DR_dx;
    word n;

    TcpipGainAccess();
    lcb = LinkTableGetEntry(domain);
    lcb->LCB_state = LS_CLOSED;
    lcb->LCB_options &= ~LO_ALWAYS_BUSY;
    if (operation == SCO_CONNECT_FAILED) {
	if (lcb->LCB_error != SDE_INTERRUPTED)
	    lcb->LCB_error = error;
	if (lcb->LCB_connection) {
	    EC_ERROR_IF((word) r->DR_ax != lcb->LCB_connection, -1);
	    for (n = lcb->LCB_semCount; n; n--)
		ThreadVSem(lcb->LCB_sem);
	    lcb->LCB_semCount = 0;
	    lcb->LCB_connection = 0;
	    error = SDE_NO_ERROR;
	}
    } else {
	for (n = lcb->LCB_closeCount; n; n--)
	    ThreadVSem(lcb->LCB_closeSem);
	lcb->LCB_closeCount = 0;
    }
    LinkTableUnlock();
    TcpipReleaseAccess();
    if (!Tcpip.regStatus)
	TcpipSendMsg(MSG_TCPIP_DELETE_LINK_ASM, domain, 0, 0, FALSE);
    else if (error && TSocketGetNumSockets())
	TSocketResetConnectionsOnLink(domain, error);
    LinkSendNotification(TSNT_CLOSED);
    return FALSE;
}

/*
 * What the DHCP client (tcpipDhcp.goc) tells the links.  Port32: the asm
 * has these calls under "if 0"; without them a link without an address
 * stays "opening" for ever when DHCP has got one.
 * TcpipDhcpLinkOpened: the link has the address; its waiters wake up.
 */
void
TcpipDhcpLinkOpened(word domain, const byte *addr)
{
    LinkControlBlock *lcb;
    SemaphoreHandle sem;
    word n;

    TcpipGainAccess();
    lcb = LinkTableGetEntry(domain);
    memcpy(&lcb->LCB_localAddr, addr, IP_ADDR_SIZE);
    lcb->LCB_state = LS_OPEN;
    n = lcb->LCB_semCount;
    sem = lcb->LCB_sem;
    lcb->LCB_semCount = 0;
    LinkTableUnlock();
    for (; n; n--)
	ThreadVSem(sem);
    LinkSendNotification(TSNT_OPEN);
    TcpipReleaseAccess();
}

/* the local address of a link and its connection handle */
dword
TcpipDhcpLocalAddr(word domain, word *connection)
{
    LinkControlBlock *lcb = LinkTableGetEntry(domain);
    dword addr = lcb->LCB_localAddr;

    *connection = lcb->LCB_connection;
    LinkTableUnlock();
    return addr;
}

/* the link address of a link: its size (a word), then its bytes; the size
 * of that */
word
TcpipDhcpLinkAddr(word domain, byte *buf, word max)
{
    LinkControlBlock *lcb = LinkTableGetEntry(domain);
    word size = lcb->LCB_linkSize;

    if (size + 2 > max || !lcb->LCB_linkAddr)
	size = 0;
    buf[0] = (byte) size;
    buf[1] = (byte) (size >> 8);
    if (size)
	memcpy(buf + 2, lcb->LCB_linkAddr, size);
    LinkTableUnlock();
    return size + 2;
}

/* the link is closed: the lease failed or ran out (SCO_CONNECT_FAILED) */
void
TcpipDhcpLinkClosed(word domain, word error)
{
    DriverRegs r;
    word connection;

    TcpipDhcpLocalAddr(domain, &connection);
    memset(&r, 0, sizeof(r));
    r.DR_ax = connection;
    r.DR_bx = domain;
    r.DR_dx = error;
    TcpipLinkClosed(SCO_CONNECT_FAILED, &r);
}

/* SCO_RECEIVE_PACKET: cx handle, dx chunk of a packet from a link driver:
 * it waits for the driver's thread in the input queue */
static Boolean
TcpipReceivePacketOp(DriverRegs *r)
{
    optr buffer = ConstructOptr(r->DR_cx, r->DR_dx);
    Boolean full, first;

    if (!Tcpip.driverThread) {
	HugeLMemFree(buffer);
	return FALSE;
    }
    first = TcpipEnqueuePacket(buffer, &full);
    if (full) {
#ifdef ERROR_CHECK
	Tcpip.dropCount++;
#endif
	HugeLMemFree(buffer);
	return FALSE;
    }
    if (first)
	TcpipSendMsg(MSG_TCPIP_RECEIVE_DATA_ASM, 0, 0, 0, FALSE);
    return FALSE;
}

/* TcpipReceivePacket: the loopback's way in */
void _pascal
TcpipReceivePacket(optr dataBuffer)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_cx = OptrToHandle(dataBuffer);
    r.DR_dx = OptrToChunk(dataBuffer);
    TcpipReceivePacketOp(&r);
}

Boolean
TcpipClientStrategy(word operation, DriverRegs *r)
{
    switch (operation) {
    case SCO_GET_PROTOCOL:
	r->DR_cx = SOCKET_PROTO_MAJOR;
	r->DR_dx = SOCKET_PROTO_MINOR;
	return FALSE;
    case SCO_ADD_DOMAIN:
	return TcpipAddDomain(r);
    case SCO_LINK_OPENED:
    case SCO_CONNECT_CONFIRMED:
	return TcpipLinkOpened(operation, r);
    case SCO_LINK_CLOSED:
    case SCO_CONNECT_FAILED:
	return TcpipLinkClosed(operation, r);
    case SCO_RECEIVE_PACKET:
	return TcpipReceivePacketOp(r);
    }
    return TRUE;		/* the others: TcpipError */
}
