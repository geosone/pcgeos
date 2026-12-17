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
       LC_DELAY, LC_RESET, LC_DHCP_ON, LC_DHCP_LEASE, LC_DHCP_BEHAVE,
       LC_DHCP_STATS, LC_ADDRCTRL };

/* LC_ADDRCTRL: the class of the link's address controller (farPtr; the
 * test's own, SGIT_ADDR_CTRL) */
static void *addrCtrlClass;

/* LC_DHCP_BEHAVE: what the DHCP server does (once each) */
#define DB_IGNORE_DISCOVER	1	/* no OFFER to the first DISCOVER */
#define DB_NAK_REQUEST		2	/* NAK to the first initial REQUEST */
#define DB_INUSE_OFFER		4	/* the offered address answers ARP */
#define DB_IGNORE_RENEW		8	/* no ACK to renewals (all of them) */
#define DB_NAK_RENEW		16	/* NAK to the first renewal */
#define DB_NO_LEASE		32	/* an ACK without the lease time */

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

/* the DHCP server of the link: a link with no address of its own */
static word dhcpMode, dhcpBehave, dhcpLease = 3600, dhcpT1, dhcpT2;
static word dhcpDiscovers, dhcpRequests, dhcpRenewals, dhcpDeclines, dhcpAcks;
static const byte dhcpOffer[4] = { 10, 0, 0, 77 };
static const byte dhcpServerAddr[4] = { 10, 0, 0, 254 };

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

/* the checksum of an IP header */
static void
IpChecksum(byte *ip, word ihl)
{
    unsigned long sum = 0;
    word i;

    ip[10] = ip[11] = 0;
    for (i = 0; i < ihl; i += 2)
	sum += (ip[i] << 8) | ip[i + 1];
    while (sum >> 16)
	sum = (sum & 0xffff) + (sum >> 16);
    sum = ~sum & 0xffff;
    ip[10] = (byte) (sum >> 8);
    ip[11] = (byte) sum;
}

static const byte *
DhcpFind(const byte *m, word size, byte code, byte *len)
{
    word i = 240;

    while (i + 1 < size && m[i] != 255) {
	if (m[i] == 0) {
	    i++;
	    continue;
	}
	if (m[i] == code) {
	    *len = m[i + 1];
	    return m + i + 2;
	}
	i += 2 + m[i + 1];
    }
    return NULL;
}

static byte *
DhcpPut(byte *p, byte code, byte len, const byte *data)
{
    *p++ = code;
    *p++ = len;
    memcpy(p, data, len);
    return p + len;
}

static byte *
DhcpPut32(byte *p, byte code, unsigned long v)
{
    byte b[4];

    b[0] = (byte) (v >> 24);
    b[1] = (byte) (v >> 16);
    b[2] = (byte) (v >> 8);
    b[3] = (byte) v;
    return DhcpPut(p, code, 4, b);
}

/*
 * A UDP packet to port 67 of the link with a DHCP server (LC_DHCP_ON):
 * the packet becomes the answer in place.  0: nothing is answered.
 */
static int
DhcpServer(byte *ip, word ihl)
{
    byte *udp = ip + ihl, *m = udp + 8, *p, type, len;
    word total = (ip[2] << 8) | ip[3], size = total - ihl - 8;
    const byte *t;
    byte reply;
    int renewal;
    static byte nakDone, offerDone, ignoreDone, inUseDone, nakRenewDone;

    if (size < 244 || m[0] != 1)
	return 0;
    t = DhcpFind(m, size, 53, &len);
    if (!t)
	return 0;
    type = *t;
    renewal = m[12] | m[13] | m[14] | m[15];
    if (type == 1) {
	dhcpDiscovers++;
	if ((dhcpBehave & DB_IGNORE_DISCOVER) && !ignoreDone) {
	    ignoreDone = 1;
	    return 0;
	}
	reply = 2;
    } else if (type == 3) {
	if (renewal) {
	    dhcpRenewals++;
	    if (dhcpBehave & DB_IGNORE_RENEW)
		return 0;
	    if ((dhcpBehave & DB_NAK_RENEW) && !nakRenewDone) {
		nakRenewDone = 1;
		reply = 6;
	    } else
		reply = 5;
	} else {
	    dhcpRequests++;
	    if ((dhcpBehave & DB_NAK_REQUEST) && !nakDone) {
		nakDone = 1;
		reply = 6;
	    } else
		reply = 5;
	}
    } else {
	if (type == 4)
	    dhcpDeclines++;
	return 0;
    }
    (void) offerDone;
    (void) inUseDone;
    m[0] = 2;
    if (reply != 6)
	memcpy(m + 16, renewal ? m + 12 : dhcpOffer, 4);	/* yiaddr */
    memcpy(m + 20, dhcpServerAddr, 4);				/* siaddr */
    memset(m + 240, 0, size - 240);
    p = m + 240;
    p = DhcpPut(p, 53, 1, &reply);
    p = DhcpPut(p, 54, 4, dhcpServerAddr);
    if (reply != 6) {
	static const byte mask[4] = { 255, 255, 255, 0 };
	static const byte gw[4] = { 10, 0, 0, 254 };
	static const byte dns[8] = { 10, 0, 0, 53, 10, 0, 0, 54 };

	if (!(dhcpBehave & DB_NO_LEASE))
	    p = DhcpPut32(p, 51, dhcpLease);
	if (dhcpT1)
	    p = DhcpPut32(p, 58, dhcpT1);
	if (dhcpT2)
	    p = DhcpPut32(p, 59, dhcpT2);
	p = DhcpPut(p, 1, 4, mask);
	p = DhcpPut(p, 3, 4, gw);
	p = DhcpPut(p, 6, 8, dns);
    }
    *p = 255;
    if (reply == 5 || reply == 2)
	dhcpAcks++;
    /* IP and UDP: from the server's port to the client's, broadcast
     * (unicast to a client that renews) */
    memcpy(ip + 12, dhcpServerAddr, 4);
    if (renewal)
	memcpy(ip + 16, m + 12, 4);
    else
	memset(ip + 16, 255, 4);
    udp[0] = 0; udp[1] = 67;
    udp[2] = 0; udp[3] = 68;
    udp[6] = udp[7] = 0;				/* no checksum */
    IpChecksum(ip, ihl);
    return 1;
}

/* a packet goes out: lost, held, or back in with the addresses swapped */
static void
Mirror(word han, word ch)
{
    MbufHeader *h;
    byte *ip;
    word total, ihl, fragField, i;
    Job j;
    int drop = 0, frag, served = 0;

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
    if (dhcpMode && ip[9] == 17 && !frag &&
	((ip[ihl + 2] << 8) | ip[ihl + 3]) == 67) {
	served = DhcpServer(ip, ihl);
	if (!served)
	    drop = 1;
    } else if (frag) {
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
    if (!drop && !served) {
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
    case LC_ADDRCTRL:
	addrCtrlClass = r->DR_farPtr;
	break;
    case LC_RESET:
	sentCount = droppedCount = deliveredCount = fragmentCount = 0;
	dropData = dropFragMask = reorder = delayTicks = 0;
	break;
    case LC_DHCP_ON:
	dhcpMode = (word) r->DR_cx;
	break;
    case LC_DHCP_LEASE:
	dhcpLease = (word) r->DR_cx;
	dhcpT1 = (word) r->DR_dx;
	dhcpT2 = (word) r->DR_bx;
	break;
    case LC_DHCP_BEHAVE:
	dhcpBehave = (word) r->DR_cx;
	dhcpDiscovers = dhcpRequests = dhcpRenewals = dhcpDeclines = 0;
	dhcpAcks = 0;
	break;
    case LC_DHCP_STATS:
	r->DR_ax = dhcpDiscovers;
	r->DR_bx = dhcpRequests;
	r->DR_cx = dhcpRenewals;
	r->DR_dx = dhcpDeclines;
	r->DR_si = dhcpAcks;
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
    case DR_SOCKET_RESOLVE_LINK_LEVEL_ADDRESS: {
	/* ARP: the first question without a buffer (is the offered address in
	 * use?) is answered when the test says so */
	static int answered;

	if ((dhcpBehave & DB_INUSE_OFFER) && !answered && !r->DR_farPtr) {
	    answered = 1;
	    r->DR_ax = SDE_NO_ERROR;
	    return FALSE;
	}
	return TRUE;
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

	    if (dhcpMode)
		return TRUE;		/* no address: DHCP */
	    p[0] = 10; p[1] = 0; p[2] = 0; p[3] = 1;
	    return FALSE;
	}
	case SGIT_ADDR_CTRL:
	    if (!addrCtrlClass)
		return TRUE;
	    r->DR_farPtr = addrCtrlClass;
	    return FALSE;
	case SGIT_REMOTE_ADDR:
	    r->DR_ax = 0;
	    return FALSE;
	}
	return TRUE;
    }
    return TRUE;
}
