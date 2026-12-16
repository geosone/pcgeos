/*
 * lnkdrv.c -- a socket link driver for the test of the TCP/IP driver
 * (Port32/Tests/Library/test_tcplink.c).  The link is a mirror: every IP
 * packet that goes out comes back in with the source and destination
 * addresses swapped, so a connection to 10.0.0.2 from 10.0.0.1 meets a
 * listener of its own on the other "host".  The test makes it lossy:
 * LNK_CONTROL (a function of its own, called through the strategy routine)
 * sets the MTU, drops the next TCP data segments, drops chosen fragments of
 * the next fragmented packet, delivers the next two packets in reverse
 * order and reads the counters.  The packets are delivered by a thread of
 * the driver (the stack holds its access lock while it sends).
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <heap.h>
#include <lmem.h>
#include <chunkarr.h>
#include <medium.h>
#include <thread.h>
#include <timer.h>
#include <string.h>
#include <Internal/socketDr.h>
#include <netutils32.h>

#define LNK_CONTROL	0x100
enum { LC_MTU = 1, LC_DROP_DATA, LC_DROP_FRAGS, LC_REORDER, LC_STATS,
       LC_DELAY, LC_RESET };

#define MAXQ	64
typedef struct {
    int		kind;			/* 0 confirm, 1 packet */
    word	han, ch, conn;
} Job;

static SocketClientStrategy *clientStrategy;
static word domainHandle, mtu = 576, localSet;
static SemaphoreHandle qLock, qCount;
static Job queue[MAXQ];
static int qHead, qTail;
static word delayTicks;
static word dropData, dropFragMask, reorder, fragSeen;
static word sentCount, droppedCount, deliveredCount, fragmentCount;
static word lastField, lastTotal;
static Job held;
static int haveHeld;

static Boolean LnkStrategy(word function, DriverRegs *r);

SocketDriverInfoStruct DriverTable = {
    { DRIVER_STRATEGY(LnkStrategy), 0, DRIVER_TYPE_SOCKET },
    NULL, 0, 0
};

static void
Enqueue(const Job *j)
{
    ThreadPSem(qLock);
    queue[qTail] = *j;
    qTail = (qTail + 1) % MAXQ;
    ThreadVSem(qLock);
    ThreadVSem(qCount);
}

static void
Deliver(const Job *j)
{
    DriverRegs in;
    MbufHeader *h;

    HugeLMemLock(j->han);
    h = LMemDeref(ConstructOptr(j->han, j->ch));
    h->MH_domain = domainHandle;
    HugeLMemUnlock(j->han);
    memset(&in, 0, sizeof(in));
    in.DR_cx = j->han;
    in.DR_dx = j->ch;
    deliveredCount++;
    clientStrategy(SCO_RECEIVE_PACKET, &in);
}

static word
LinkThread(word arg)
{
    (void) arg;
    for (;;) {
	Job j;

	ThreadPSem(qCount);
	ThreadPSem(qLock);
	j = queue[qHead];
	qHead = (qHead + 1) % MAXQ;
	ThreadVSem(qLock);
	if (delayTicks)
	    TimerSleep(delayTicks);
	if (j.kind == 0) {
	    DriverRegs in;

	    memset(&in, 0, sizeof(in));
	    in.DR_ax = j.conn;
	    in.DR_bx = domainHandle;
	    clientStrategy(SCO_CONNECT_CONFIRMED, &in);
	} else
	    Deliver(&j);
    }
    return 0;
}

/* a packet goes out: lost, held, or back in with the addresses swapped */
static void
Mirror(word han, word ch)
{
    MbufHeader *h;
    byte *ip;
    word total, ihl, fragField, i;
    Job j;
    int drop = 0, frag;

    HugeLMemLock(han);
    h = LMemDeref(ConstructOptr(han, ch));
    ip = (byte *) h + h->MH_dataOffset;
    total = (ip[2] << 8) | ip[3];
    ihl = (ip[0] & 15) * 4;
    fragField = (ip[6] << 8) | ip[7];
    frag = (fragField & 0x3fff) != 0;
    sentCount++;
    lastField = fragField;
    lastTotal = total;
    if (frag) {
	fragmentCount++;
	if (dropFragMask & (1 << fragSeen))
	    drop = 1;
	fragSeen++;
	if (!(fragField & 0x2000))
	    fragSeen = 0;		/* the last fragment ends the packet */
    } else if (fragField & 0x2000) {
	fragmentCount++;
	if (dropFragMask & 1)
	    drop = 1;
	fragSeen = 1;
    } else if (ip[9] == 6 && dropData && total > ihl + ((ip[ihl + 12] >> 4) * 4)) {
	drop = 1;
	dropData--;
    }
    if (!drop) {
	for (i = 0; i < 4; i++) {
	    byte t = ip[12 + i];

	    ip[12 + i] = ip[16 + i];
	    ip[16 + i] = t;
	}
    }
    HugeLMemUnlock(han);
    if (drop) {
	droppedCount++;
	HugeLMemFree(ConstructOptr(han, ch));
	return;
    }
    j.kind = 1;
    j.han = han;
    j.ch = ch;
    j.conn = 0;
    if (reorder) {
	if (!haveHeld) {
	    held = j;
	    haveHeld = 1;
	    return;
	}
	Enqueue(&j);
	Enqueue(&held);
	haveHeld = 0;
	reorder--;
	return;
    }
    Enqueue(&j);
}

static Boolean
Control(DriverRegs *r)
{
    switch ((word) r->DR_ax) {
    case LC_MTU:
	mtu = (word) r->DR_cx;
	break;
    case LC_DROP_DATA:
	dropData = (word) r->DR_cx;
	break;
    case LC_DROP_FRAGS:
	dropFragMask = (word) r->DR_cx;
	fragSeen = 0;
	break;
    case LC_REORDER:
	reorder = (word) r->DR_cx;
	break;
    case LC_DELAY:
	delayTicks = (word) r->DR_cx;
	break;
    case LC_STATS:
	r->DR_cx = sentCount;
	r->DR_dx = droppedCount;
	r->DR_bx = deliveredCount;
	r->DR_bp = fragmentCount;
	r->DR_si = lastField;
	r->DR_ax = lastTotal;
	break;
    case LC_RESET:
	sentCount = droppedCount = deliveredCount = fragmentCount = 0;
	dropData = dropFragMask = reorder = delayTicks = 0;
	break;
    }
    return FALSE;
}

static Boolean
LnkStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
    case DR_EXIT:
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    case LNK_CONTROL:
	return Control(r);
    case DR_SOCKET_REGISTER:
	clientStrategy = (SocketClientStrategy *) r->DR_farPtr;
	domainHandle = (word) r->DR_bx;
	if (!qLock) {
	    qLock = ThreadAllocSem(1);
	    qCount = ThreadAllocSem(0);
	    HandleModifyOwner(qLock, GeodeGetCodeProcessHandle());
	    HandleModifyOwner(qCount, GeodeGetCodeProcessHandle());
	    ThreadCreate(PRIORITY_STANDARD, 0, LinkThread, 4096,
			 GeodeGetCodeProcessHandle());
	}
	r->DR_bx = 1;
	r->DR_cx = (sizeof(SequencedHeader) << 8) | sizeof(DatagramHeader);
	r->DR_ax = SDE_NO_ERROR;
	return FALSE;
    case DR_SOCKET_UNREGISTER:
	r->DR_bx = domainHandle;
	return FALSE;
    case DR_SOCKET_ALLOC_CONNECTION:
	r->DR_ax = 7;
	return FALSE;
    case DR_SOCKET_LINK_CONNECT_REQUEST: {
	Job j;

	j.kind = 0;
	j.han = j.ch = 0;
	j.conn = (word) r->DR_bx;
	localSet = 1;
	Enqueue(&j);
	return FALSE;
    }
    case DR_SOCKET_DISCONNECT_REQUEST:
    case DR_SOCKET_STOP_LINK_CONNECT:
    case DR_SOCKET_CLOSE_MEDIUM:
    case DR_SOCKET_MEDIUM_CONNECT_REQUEST:
	return FALSE;
    case DR_SOCKET_SEND_DATAGRAM:
	Mirror((word) r->DR_dx, (word) r->DR_bp);
	return FALSE;
    case DR_SOCKET_RESOLVE_ADDR:
	if ((word) r->DR_ax >= (word) r->DR_cx)
	    memcpy(r->DR_esDi, r->DR_dsSi, (word) r->DR_cx);
	r->DR_cx = (word) r->DR_cx;
	return FALSE;
    case DR_SOCKET_GET_INFO:
	switch (r->DR_ax) {
	case SGIT_MEDIA_LIST: {
	    MediumType *m = ChunkArrayAppend(ConstructOptr(r->DR_dx, r->DR_si),
					     sizeof(MediumType));

	    if (!m)
		return TRUE;
	    m->MET_manuf = MANUFACTURER_ID_GEOWORKS;
	    m->MET_id = GMID_SERIAL_CABLE;
	    return FALSE;
	}
	case SGIT_MEDIUM_AND_UNIT:
	    r->DR_cx = MANUFACTURER_ID_GEOWORKS;
	    r->DR_dx = GMID_SERIAL_CABLE;
	    r->DR_bx = MUT_NONE;
	    r->DR_bp = 0;
	    return FALSE;
	case SGIT_MTU:
	    r->DR_ax = mtu;
	    return FALSE;
	case SGIT_LOCAL_ADDR: {
	    byte *p = r->DR_farPtr;

	    p[0] = 10; p[1] = 0; p[2] = 0; p[3] = 1;
	    return FALSE;
	}
	case SGIT_REMOTE_ADDR:
	    r->DR_ax = 0;
	    return FALSE;
	}
	return TRUE;
    }
    return TRUE;
}
