/*
 * irlapNative.c -- the native interface of the IRLAP driver (irlap.asm:
 * IrlapNativeRegister, ...Unregister, the requests; the driver thread of a
 * station = IrlapRecvLoop / the event thread; Port32/ABI.md 13ig stage 10).
 * A client owns a station on its serial port; one thread per client ticks the
 * station (input, timers, events), the requests post events under the lock
 * of the client (the asm posted messages to the event thread).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <sem.h>
#include <thread.h>
#include <timer.h>
#include <geode.h>
#include <heap.h>
#include <initfile.h>
#include <geosdriver.h>
#include "irlapInt.h"
#include "irlapNative.h"

#define MAX_CLIENTS	2
#define IRLAP_REQUESTS	32

typedef struct {
    word	code, cx, len;
    dword	dxbp;
    Boolean	front;
    byte	data[2100];
} Request;

typedef struct {
    Boolean		used;
    Boolean		socket;
    Boolean		quit;
    IrlapPort		*port;
    IrlapStation	*st;
    IrlapLine		line;
    IrlapClientCallback	*cb;
    void		*cctx;
    word		domain;
    ThreadHandle	thread, owner;
    word		depth;
    SemaphoreHandle	lock, gone, ready;
    dword		devAddr;
    Request		req[IRLAP_REQUESTS];
    word		reqHead, reqCount;
} Client;

static Client clients[MAX_CLIENTS];
static void TakeRequests(Client *c);

static void
Lock(Client *c)
{
    ThreadHandle me = (ThreadHandle) ThreadGetInfo(0, TGIT_THREAD_HANDLE);

    if (c->owner == me && c->depth) {
	c->depth++;
	return;
    }
    ThreadPSem(c->lock);
    c->owner = me;
    c->depth = 1;
}

static void
Unlock(Client *c)
{
    if (--c->depth == 0) {
	c->owner = 0;
	ThreadVSem(c->lock);
    }
}

static Client *
Find(dword handle)
{
    if (handle < 1 || handle > MAX_CLIENTS || !clients[handle - 1].used) {
	return NULL;
    }
    return &clients[handle - 1];
}

static void
Indicate(void *ctx, const IrlapIndication *ind)
{
    Client *c = ctx;

    if (c->cb) {
	c->cb(c->cctx, (word) (c - clients + 1), ind);
    }
}

static word
ClientThread(word arg)
{
    Client *c = &clients[arg];

    c->port = IrlapPortCreate(&c->line, c->devAddr, Indicate, c);
    ThreadVSem(c->ready);
    if (!c->port) {
	ThreadVSem(c->gone);
	return 0;
    }
    for (;;) {
	Lock(c);
	if (c->quit) {
	    Unlock(c);
	    break;
	}
	TakeRequests(c);
	IrlapPortTick(c->port);
	Unlock(c);
	TimerSleep(1);
    }
    /* what the thread allocated, it frees (the heap of ansic is per thread) */
    IrlapPortDestroy(c->port);
    c->port = NULL;
    ThreadVSem(c->gone);
    return 0;
}

static SemaphoreHandle
NewSem(word v)
{
    SemaphoreHandle s = ThreadAllocSem(v);

    HandleModifyOwner(s, GeodeGetCodeProcessHandle());
    return s;
}

/* IrlapLinkInit: the random numbers start from the tick counter, the device
 * address is a random number */
static dword
IrlapDeviceAddress(void)
{
    IrlapSeedRandom((word) TimerGetCount());
    return IrlapGenerateRandom32();
}

static Boolean
Register(word function, DriverRegs *r)
{
    int i;
    Client *c = NULL;
    word port = (word) r->DR_ax;
    Boolean socket = function == NIR_REGISTER_SOCKET_CLIENT;

    for (i = 0; i < MAX_CLIENTS; i++) {
	if (!clients[i].used) {
	    c = &clients[i];
	    break;
	}
    }
    if (!c) {
	r->DR_bx = IE_CANNOT_ALLOCATE_CLIENT;
	return TRUE;
    }
    memset(c, 0, sizeof(*c));
    port = IrlapIniPort(port);
    c->cb = (IrlapClientCallback *) r->DR_farPtr;
    c->cctx = r->DR_esDi;
    c->socket = socket;
    if (socket) {
	c->domain = (word) r->DR_bx;
    }
    if (!IrlapSerialOpen(&c->line, port, IRLAP_SB_9600)) {
	r->DR_bx = IE_INITIALIZATION_ERROR;
	return TRUE;
    }
    /* the first transaction waits for a quiet line (the asm sleeps for it) */
    TimerSleep(IRLAP_CHECK_BUSY_TICKS);
    c->devAddr = IrlapDeviceAddress();
    c->lock = NewSem(1);
    c->gone = NewSem(0);
    c->ready = NewSem(0);
    c->used = TRUE;
    /* the thread makes the station: what a thread allocates, it frees */
    c->thread = ThreadCreate(PRIORITY_STANDARD, (word) (c - clients),
			     ClientThread, 8192, GeodeGetCodeProcessHandle());
    if (c->thread) {
	ThreadPSem(c->ready);
    }
    if (!c->thread || !c->port) {
	c->used = FALSE;
	IrlapSerialClose(&c->line);
	ThreadFreeSem(c->lock);
	ThreadFreeSem(c->gone);
	ThreadFreeSem(c->ready);
	r->DR_bx = IE_INITIALIZATION_ERROR;
	return TRUE;
    }
    c->st = IrlapPortStation(c->port);
    Lock(c);
    c->st->IS_env.getParams = IrlapIniParams;
    if (socket) {
	IrlapIniAddress(c->st);
    }
    c->st->IS_maxIFrameSize = IRLAP_DEFAULT_IFRAME_SIZE;
    if (socket) {
	c->st->IS_status |= ISS_SOCKET_CLIENT;
    } else if (r->DR_dsSi) {
	memcpy(c->st->IS_discoveryXIDFrame.IDXF_discoveryInfo, r->DR_dsSi,
	       IRLAP_DISCOVERY_INFO_SIZE);
	c->st->IS_discoveryXIDFrame.IDXF_version = 0x10;	/* IDXF_VERSION_1_0 */
    }
    Unlock(c);
    r->DR_bx = (dword) (c - clients + 1);
    return FALSE;
}

static void
Unregister(Client *c, DriverRegs *r)
{
    /* let the last frame (a disconnect) go before the port is closed */
    TimerSleep(15);
    Lock(c);
    c->quit = TRUE;
    Unlock(c);
    ThreadPSem(c->gone);
    r->DR_bx = c->domain;
    IrlapSerialClose(&c->line);
    ThreadFreeSem(c->lock);
    ThreadFreeSem(c->gone);
    ThreadFreeSem(c->ready);
    c->used = FALSE;
}

/* the request waits in a slot of the client; the driver thread makes the
 * event of it (the memory of the events is the thread's: the heap of the
 * ansic library is per geode and thread) */
static Boolean
Post(Client *c, word code, word cx, dword dxbp, const void *data, word len,
     Boolean urgent)
{
    Request *q;

    Lock(c);
    if (c->reqCount >= IRLAP_REQUESTS || len > sizeof(q->data)) {
	Unlock(c);
	return FALSE;
    }
    q = &c->req[(c->reqHead + c->reqCount) % IRLAP_REQUESTS];
    q->code = code;
    q->cx = cx;
    q->dxbp = dxbp;
    q->len = len;
    q->front = urgent;
    if (len) {
	memcpy(q->data, data, len);
    }
    c->reqCount++;
    Unlock(c);
    return TRUE;
}

/* in the thread of the client */
static void
TakeRequests(Client *c)
{
    while (c->reqCount) {
	Request *q = &c->req[c->reqHead];

	IrlapPostLocalDataEx(c->st, q->code, q->cx, q->dxbp, q->data, q->len,
			     q->front);
	c->reqHead = (word) ((c->reqHead + 1) % IRLAP_REQUESTS);
	c->reqCount--;
    }
}

#define REQ(x)	((word) ((ILE_REQUEST << 8) | (x)))
#define RSP(x)	((word) ((ILE_RESPONSE << 8) | (x)))

/* data and unit data: the size is checked against the negotiated one;
 * an expedited native request is a UI frame */
static Boolean
DataRequest(Client *c, word function, DriverRegs *r, Boolean urgent)
{
    word size = (word) r->DR_cx;
    word code;

    if (size == 0) {
	r->DR_di = IE_DATA_FRAME_TOO_SMALL;
	return TRUE;
    }
    if (size > c->st->IS_maxIFrameSize) {
	r->DR_di = IE_DATA_FRAME_TOO_BIG;
	return TRUE;
    }
    if (function == NIR_UNITDATA_REQUEST ||
	(!c->socket && (r->DR_si & 1))) {
	code = REQ(IRV_UNIT_DATA);
    } else {
	code = REQ(IRV_DATA);
    }
    if (!Post(c, code, size, r->DR_si, r->DR_dsSi, size, urgent)) {
	r->DR_di = IE_SHORT_OF_RESOURCE;
	return TRUE;
    }
    return FALSE;
}

Boolean
IrlapNativeStrategy(word function, DriverRegs *r)
{
    Boolean urgent = (function & NIR_URGENT_MASK) != 0;
    Client *c;
    IrlapIndication ind;

    function &= (word) ~NIR_URGENT_MASK;
    if (function == NIR_REGISTER_NATIVE_CLIENT ||
	function == NIR_REGISTER_SOCKET_CLIENT) {
	return Register(function, r);
    }
    if (function == NIR_ADD_IRLAP_DOMAIN || function == NIR_QOS_REQUEST) {
	return FALSE;				/* not supported */
    }
    c = Find(r->DR_bx);
    if (!c) {
	return TRUE;
    }
    switch (function) {
    case NIR_UNREGISTER:
	Unregister(c, r);
	break;
    case NIR_DISCOVERY_REQUEST:
	Post(c, REQ(IRV_DISCOVERY), (word) r->DR_cx, r->DR_dx, NULL, 0, urgent);
	break;
    case NIR_DISCOVERY_RESPONSE:
	/* only the discovery info of the next discovery frames */
	Lock(c);
	memcpy(c->st->IS_discoveryXIDFrame.IDXF_discoveryInfo, r->DR_dsSi,
	       IRLAP_DISCOVERY_INFO_SIZE);
	Unlock(c);
	break;
    case NIR_UNITDATA_REQUEST:
    case NIR_DATA_REQUEST:
	if (DataRequest(c, function, r, urgent)) {
	    return TRUE;
	}
	break;
    case NIR_CONNECT_REQUEST:
	Post(c, REQ(IRV_CONNECT), (word) r->DR_ax, 0, r->DR_dsSi,
	     sizeof(IrlapQos), urgent);
	break;
    case NIR_CONNECT_RESPONSE:
	Post(c, RSP(IRSV_CONNECT), 0, 0, r->DR_dsSi, sizeof(IrlapQos), urgent);
	break;
    case NIR_SNIFF_REQUEST:
	Post(c, REQ(IRV_SNIFF), 0, 0, NULL, 0, FALSE);
	break;
    case NIR_STATUS_REQUEST: {
	int i;
	word status = 0;

	Lock(c);
	if (c->st->IS_pendingData) {
	    status = CS_UNACKED_DATA;
	}
	for (i = 0; i < IRLAP_MAX_WINDOWS && !status; i++) {
	    if (c->st->IS_store[i].IW_flags & IWF_VALID) {
		status = CS_UNACKED_DATA;
	    }
	}
	memset(&ind, 0, sizeof(ind));
	ind.type = NII_STATUS_CONFIRMATION;
	ind.status = status;
	Indicate(c, &ind);
	Unlock(c);
	break;
    }
    case NIR_RESET_REQUEST:
	Post(c, REQ(IRV_RESET), 0, 0, NULL, 0, FALSE);
	break;
    case NIR_RESET_RESPONSE:
	Post(c, RSP(IRSV_RESET), 0, 0, NULL, 0, FALSE);
	break;
    case NIR_DISCONNECT_REQUEST:
	Lock(c);
	c->st->IS_status |= ISS_PENDING_DISCONNECT;
	Unlock(c);
	Post(c, REQ(IRV_DISCONNECT), 0, 0, NULL, 0, urgent);
	break;
    case NIR_ABORT_SNIFF:
    case NIR_FLUSH_DATA_REQUESTS:
	break;			/* control events of the asm: not ported */
    case NIR_SET_SNIFF_VARIABLES:
	Lock(c);
	c->st->IS_sleepTime = (word) r->DR_ax;
	Unlock(c);
	break;
    case NIR_PRIMARY_REQUEST:
	Post(c, (word) ((ILE_LOCAL_BUSY << 8) | ILBV_SXCHG_REQ), 0, 0, NULL, 0,
	     FALSE);
	break;
    case NIR_PRIMARY_RESPONSE:
	Post(c, RSP(IRSV_SXCHG), (word) r->DR_cx, 0, NULL, 0, FALSE);
	break;
    default:
	return TRUE;
    }
    return FALSE;
}

/* for the socket layer (irlapSocket.c) */
IrlapStation *
IrlapNativeStation(word handle)
{
    Client *c = Find(handle);

    return c ? c->st : NULL;
}

void
IrlapNativeLock(word handle)
{
    Client *c = Find(handle);

    if (c) {
	Lock(c);
    }
}

void
IrlapNativeUnlock(word handle)
{
    Client *c = Find(handle);

    if (c) {
	Unlock(c);
    }
}
