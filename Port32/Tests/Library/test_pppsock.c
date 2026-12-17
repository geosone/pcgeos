/*
 * test_pppsock.c -- the PPP driver (Driver/Socket/PPP) as the link driver
 * of the TCP/IP driver, over the serial driver on a pseudo terminal: the
 * test is the far end of the line.  A thread of the test is the PPP peer
 * (ppppeer.h): it negotiates LCP, authenticates the client (PAP, CHAP, MS-CHAP
 * in a second session), assigns 10.0.0.2 with IPCP and sends every IP
 * datagram of the client back with the addresses swapped, so that the
 * sockets of the test talk to themselves through tcpip, PPP, the serial
 * driver and the pty: a UDP datagram, UDP in fragments, a TCP connection
 * with data both ways.  The link is closed with LCP Terminate.  The pty is
 * the line; no serial hardware, no modem.
 */
#define _GNU_SOURCE
#include "geoworks.h"
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <lmem.h>
#include <chunkarr.h>
#include <medium.h>
#include <disk.h>
#include <timer.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>
#include <Internal/socketDr.h>

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

extern const unsigned char socket_geode[], netutils_geode[], tcpip_geode[],
    resolver_geode[], accpnt_geode[], ansic_geode[], math_geode[],
    ui_geode[], config_geode[], color_geode[], ppp_geode[], stream_geode[],
    serial_geode[], modem_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, ppp_geode_size, stream_geode_size, serial_geode_size,
    modem_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static int trace;

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

typedef unsigned short word;
#include "ppppeer.h"

/* ---- the peer: a thread at the master side of the pty ---- */

static int master;
static volatile int peerStop, peerReset, peerAuth, peerMs, peerStart, peerCcp;
static volatile int mirrored, mirrorBytes;

/* an IP datagram of the client goes back with the addresses swapped */
static void Mirror(const unsigned char *d, int n)
{
    unsigned char p[2200];
    int i;

    if (n > (int) sizeof(p) || n < 20)
	return;
    memcpy(p, d, n);
    for (i = 0; i < 4; i++) {
	p[12 + i] = d[16 + i];
	p[16 + i] = d[12 + i];
    }
    mirrored++;
    mirrorBytes += n;
    SendIpOut(p, n);
}

static void Flush(void)
{
    int at = 0;

    while (at < P.outLen) {
	ssize_t n = write(master, P.out + at, P.outLen - at);

	if (n > 0)
	    at += (int) n;
	else
	    TimerSleep(1);
    }
    P.outLen = 0;
}

/* ---- the peer as a Hayes modem, until it connects ---- */

static volatile int peerModem;		/* the line is a modem */
static volatile int modemPhase;		/* 0 commands, 1 the line (PPP) */
static volatile int mDials, mResets, mFactory, mHangups, mEscapes;
static char mDial[60], mInits[300], mLine[120];
static int mLen, mPlus;
static dword mLast;

static void MReply(const char *r)
{
    char b[80];

    sprintf(b, "\r\n%s\r\n", r);
    if (write(master, b, strlen(b)) < 0)
	fails++;
}

static void MCommand(const char *line)
{
    char up[120];
    const char *at, *d;
    int k;

    for (k = 0; line[k] && k < 119; k++)
	up[k] = (char) (line[k] >= 'a' && line[k] <= 'z' ? line[k] - 32 : line[k]);
    up[k] = 0;
    at = strstr(up, "AT");
    if (!at)
	return;
    at += 2;
    if (*at == 'D') {
	d = at + 1;
	strncpy(mDial, d, sizeof(mDial) - 1);
	mDials++;
	MReply("CONNECT 4800");
	modemPhase = 1;
    } else if (!strncmp(at, "H0", 2)) {
	mHangups++;
	MReply("OK");
    } else if (*at == 'Z') {
	mResets++;
	MReply("OK");
    } else if (!strncmp(at, "&F", 2)) {
	mFactory++;
	MReply("OK");
    } else {
	if (strlen(mInits) + strlen(at) + 2 < sizeof(mInits)) {
	    strcat(mInits, at);
	    strcat(mInits, ";");
	}
	MReply("OK");
    }
}

/* the bytes of the line while the peer is a modem; the number used (it
 * stops after the CONNECT: the rest is PPP) */
static int HayesFeed(const unsigned char *b, int n)
{
    int i;

    for (i = 0; i < n && !modemPhase; i++) {
	char c = (char) b[i];

	if (write(master, &c, 1) < 0)		/* echo */
	    fails++;
	if (c == '\r') {
	    mLine[mLen] = 0;
	    mLen = 0;
	    MCommand(mLine);
	} else if (mLen < (int) sizeof(mLine) - 1)
	    mLine[mLen++] = c;
    }
    return i;
}

static word PeerThread(word arg)
{
    unsigned char buf[512];
    int resend = 0, resend2 = 0;

    (void) arg;
    while (!peerStop) {
	ssize_t n;

	if (peerReset) {
	    memset(&P, 0, sizeof(P));
	    P.auth = peerAuth;
	    P.msChap = peerMs;
	    P.dialIn = peerStart;
	    P.ccp = peerCcp;
	    if (peerStart) {
		/* the peer calls: its configure request first */
		SendLcpReq();
		Flush();
	    }
	    P.user = "alice";
	    P.secret = "wonderland";
	    peerReset = 0;
	}
	/* the calling peer: its configure request again, as its restart timer
	 * does, until the client has answered */
	if (peerStart && P.lcpSentReq && !P.lcpPeerAcked && ++resend >= 100) {
	    resend = 0;
	    SendLcpReq();
	    Flush();
	}
	/* the answering peer's IPCP request again, as its restart timer does (the
	 * client may not have been ready for the first, with no authentication) */
	if (!peerStart && P.ipcpSentReq && !P.ipcpAcked && ++resend2 >= 100) {
	    resend2 = 0;
	    SendIpcpReq();
	    Flush();
	}
	n = read(master, buf, sizeof(buf));
	if (n > 0) {
	    int at = 0;

	    if (peerModem && !modemPhase)
		at = HayesFeed(buf, (int) n);
	    /* the escape sequence, once the link is down: the pluses */
	    if (peerModem && modemPhase && P.termReq && at < n) {
		int k, only = 1;

		for (k = at; k < n; k++)
		    if (buf[k] != '+')
			only = 0;
		if (only) {
		    mPlus += (int) n - at;
		    mLast = TimerGetCount();
		    continue;
		}
		mPlus = 0;
	    }
	    if (at < n)
		PeerFeed(buf + at, (int) n - at);
	    Flush();
	} else {
	    if (peerModem && modemPhase && P.termReq && mPlus >= 3 &&
		TimerGetCount() - mLast >= 50) {
		mPlus = 0;
		mEscapes++;
		modemPhase = 0;
		MReply("OK");
	    }
	    TimerSleep(1);
	}
    }
    return 0;
}

/* ---- the sockets ---- */

typedef struct {
    word	port, manuf;
    word	domainSize;
    char	*domain;
    word	addressSize;
} SAddr;
typedef struct {
    SAddr	a;
    unsigned char bytes[24];
} FullAddr;

enum { E_REGISTER = 0, E_CREATE, E_BIND, E_BINDDOM, E_SKIP1, E_SKIP2,
       E_CONNECT, E_LISTEN, E_CHECKLISTEN, E_ACCEPT, E_PEER, E_NAME, E_SEND,
       E_RECV, E_CLOSESEND, E_CLOSE, E_CLOSEMEDIUM, E_CHECKREADY,
       E_INTERRUPT, E_ADDLOAD = 19, E_ADDLOADDOM, E_REMLOAD, E_REMLOADDOM,
       E_GETDOMAINS, E_GETMEDIA, E_ADDRMEDIUM, E_ADDRCTRL, E_ADDRSIZE,
       E_CHECKMEDIUM, E_RESOLVE, E_CREATERESOLVED, E_GETOPT = 62,
       E_OPENMEDIUM = 64, E_INTRESOLVE, E_MEDIUMADDR = 68,
       E_MEDIUMBUSY = 72, E_RESOLVELINK = 74, E_SETOPT = 63, E_RESET = 70,
       E_LAST = E_RESOLVELINK };
static void *fn[E_LAST + 1];

#define SDT_DATAGRAM	0
#define SDT_STREAM	2
#define SSF_ADDRESS	0x8000
#define SRF_ADDRESS	0x8000
#define SE_NORMAL	0
#define SE_TIMED_OUT	13
#define MANUF_16BIT	12

typedef struct { word port, manuf; } SPort;
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
typedef int ConnectFn(word, SAddr *, int);
typedef int ListenFn(word, int);
typedef unsigned short AcceptFn(word, int);
typedef int OpenFn(SAddr *, int);
typedef int CloseMediumFn(const char *, MediumAndUnit *, int);
#define F(type, n)	((type *) fn[n])

static SPort Port(word n)
{
    SPort p;

    p.port = n;
    p.manuf = MANUF_16BIT;
    return p;
}

static word accpnt;

/* a host behind the PPP link: the link address (LT_ID and the access
 * point), then the four bytes of the IP address */
static void HostAddr(FullAddr *a, const char *host, word port)
{
    unsigned v[4] = { 0, 0, 0, 0 };

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[0] = 3;
    a->bytes[1] = 0;
    a->bytes[2] = 1;			/* LT_ID */
    a->bytes[3] = (unsigned char) accpnt;
    a->bytes[4] = (unsigned char) (accpnt >> 8);
    a->bytes[5] = (unsigned char) v[0];
    a->bytes[6] = (unsigned char) v[1];
    a->bytes[7] = (unsigned char) v[2];
    a->bytes[8] = (unsigned char) v[3];
    a->a.addressSize = 9;
}

/* the address with a phone number of the modem (LT_ADDR, no null) */
static void HostAddrPhone(FullAddr *a, const char *host, word port, const char *phone)
{
    unsigned v[4] = { 0, 0, 0, 0 };
    int n = (int) strlen(phone), i;

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[0] = (unsigned char) (1 + n);
    a->bytes[1] = 0;
    a->bytes[2] = 0;			/* LT_ADDR */
    memcpy(a->bytes + 3, phone, n);
    for (i = 0; i < 4; i++)
	a->bytes[3 + n + i] = (unsigned char) v[i];
    a->a.addressSize = (word) (3 + n + 4);
}

static void Fill(char *buf, int n, int seed)
{
    int i;

    for (i = 0; i < n; i++)
	buf[i] = (char) ((i + seed) * 7 + 3);
}

static struct {
    word	sock;
    FullAddr	addr;
    volatile int result, done;
} cl;

static word ConnectThread(word arg)
{
    (void) arg;
    cl.result = F(ConnectFn, E_CONNECT)(cl.sock, &cl.addr.a, 1200);
    cl.done = 1;
    return 0;
}

static void Udp(void)
{
    word a, b;
    FullAddr to;
    char buf[4000], big[3000];
    int n;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(a && b && a != b);
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);
    HostAddr(&to, "10.0.0.1", 2000);
    n = F(SendFn, E_SEND)(a, "hello", 5, SSF_ADDRESS, &to.a);
    CHECK(n == SE_NORMAL);
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 600, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "hello", 5));
    /* larger than the MTU of the link: fragments */
    Fill(big, sizeof(big), 1);
    CHECK(F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 600, 0, NULL);
    CHECK(n == (int) sizeof(big) && !memcmp(buf, big, sizeof(big)));
    printf("   udp: mirrored %d frames\n", mirrored);
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
}

static void Tcp(void)
{
    word l, c, a;
    char buf[8000], data[6000];
    int n, total, i;
    dword t0;

    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    CHECK(F(BindFn, E_BIND)(l, Port(4000), 0) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_NORMAL);
    c = F(CreateFn, E_CREATE)(SDT_STREAM);
    HostAddr(&cl.addr, "10.0.0.1", 4000);
    cl.sock = c;
    cl.done = 0;
    cl.result = -1;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ConnectThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    a = F(AcceptFn, E_ACCEPT)(l, 1200);
    CHECK(a != 0 && a != l && a != c);
    for (i = 0; i < 400 && !cl.done; i++)
	TimerSleep(3);
    CHECK(cl.done && cl.result == SE_NORMAL);
    if (!a || cl.result != SE_NORMAL)
	return;
    Fill(data, sizeof(data), 5);
    CHECK(F(SendFn, E_SEND)(c, data, 5000, 0, NULL) == SE_NORMAL);
    total = 0;
    t0 = TimerGetCount();
    while (total < 5000 && TimerGetCount() - t0 < 3600) {
	n = F(RecvFn, E_RECV)(a, buf + total, sizeof(buf) - total, 300, 0,
			      NULL);
	if (n < 0)
	    break;
	total += n;
    }
    printf("   tcp: %d bytes, mirrored %d frames\n", total, mirrored);
    CHECK(total == 5000 && !memcmp(buf, data, 5000));
    /* and back */
    Fill(data, sizeof(data), 6);
    CHECK(F(SendFn, E_SEND)(a, data, 3000, 0, NULL) == SE_NORMAL);
    total = 0;
    t0 = TimerGetCount();
    while (total < 3000 && TimerGetCount() - t0 < 3600) {
	n = F(RecvFn, E_RECV)(c, buf + total, sizeof(buf) - total, 300, 0,
			      NULL);
	if (n < 0)
	    break;
	total += n;
    }
    CHECK(total == 3000 && !memcmp(buf, data, 3000));
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
}

/* ---- the status notifications of the driver (the GCN list) and the
 * functions of the dialup application ---- */

static QueueHandle gq;
static int notices[64], nNotices;
#define GCNSLT_PPP_STATUS_NOTIFICATIONS	66

static void Drain(void)
{
    while (GeodeInfoQueue(gq)) {
	EventHandle ev = QueueGetMessage(gq);
	Message m = ObjGetMessageInfo(ev, NULL);
	dword size;
	const word *p = KernelEventParams(ev, &size);
	word w[3] = { 0, 0, 0 };

	memcpy(w, p, size < sizeof(w) ? size : sizeof(w));
	if (m == KMSG_META_NOTIFY && w[1] == GWNT_PPP_STATUS_NOTIFICATION &&
	    nNotices < 64)
	    notices[nNotices++] = w[2] & 0xe000;
	ObjFreeMessage(ev);
    }
}

/* the statuses seen so far contain these (PPPStatus) in this order */
static int SawInOrder(const int *want, int n)
{
    int i, at = 0;

    for (i = 0; i < nNotices && at < n; i++)
	if (notices[i] == want[at])
	    at++;
    return at == n;
}

static GeodeHandle pppDr;

/* CInclude/Internal/ppp.h */
#define PPP_ID_GET_BAUD_RATE	0x4000
#define PPP_ID_GET_BYTES_SENT	0x4002
#define PPP_ID_GET_BYTES_RECEIVED 0x4004
#define PPP_ID_FORCE_DISCONNECT	0x400a
#define PPP_STATUS_OPENING	0x0000
#define PPP_STATUS_DIALING	0x2000
#define PPP_STATUS_CONNECTING	0x4000
#define PPP_STATUS_OPEN		0x6000
#define PPP_STATUS_CLOSING	0x8000
#define PPP_STATUS_CLOSED	0xa000

/* the driver, loaded already (by tcpip): one more reference */
static void GetPpp(void)
{
    GeodeLoadError le;

    if (pppDr)
	return;
    FilePushDir();
    FileSetCurrentPath(SP_SYSTEM, "socket");
    pppDr = GeodeUseDriver("ppp.geo", 7, 2, &le);
    FilePopDir();
    CHECK(pppDr != 0);
}

static unsigned long IdCall(word fn, word *ax)
{
    DriverRegs r;

    GetPpp();
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(GeodeInfoDriver(pppDr), fn, &r));
    if (ax)
	*ax = (word) r.DR_ax;
    return ((unsigned long) (word) r.DR_dx << 16) | (word) r.DR_ax;
}

enum { M_NORMAL, M_FORCE, M_PASSIVE, M_MODEM_ADDR, M_MODEM_ACC };
static word accpntModem;

static void Session(const char *name, int auth, int ms, int mode)
{
    FullAddr to;
    MediumAndUnit mau;
    int e, i, modem = mode >= M_MODEM_ADDR, normal = mode == M_NORMAL || mode == M_MODEM_ACC;
    word ax, savedAccpnt = accpnt;

    printf("== %s\n", name);
    peerAuth = auth;
    peerMs = ms;
    peerStart = mode == M_PASSIVE;
    peerModem = modem;
    modemPhase = 0;
    mDials = mResets = mFactory = mHangups = mEscapes = mPlus = mLen = 0;
    mDial[0] = mInits[0] = 0;
    if (mode == M_MODEM_ACC)
	accpnt = accpntModem;
    peerReset = 1;
    for (i = 0; i < 100 && peerReset; i++)
	TimerSleep(1);
    mirrored = mirrorBytes = 0;
    nNotices = 0;
    Drain();
    nNotices = 0;
    memset(&mau, 0, sizeof(mau));
    mau.MU_medium.MET_manuf = MANUFACTURER_ID_GEOWORKS;
    mau.MU_medium.MET_id = GMID_SERIAL_CABLE;
    mau.MU_unitType = MUT_INT;
    mau.MU_unit = 0;				/* COM1 */
    if (mode == M_PASSIVE) {
	DriverRegs r;

	/* the call came in: PPP opens passively and tells tcpip */
	GetPpp();
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = &mau;
	e = DriverCall(GeodeInfoDriver(pppDr), DR_SOCKET_MEDIUM_ACTIVATED, &r);
	/* (the peer reads the last ack a moment later) */
	for (i = 0; i < 100 && !P.ipcpAcked; i++)
	    TimerSleep(1);
	printf("   passive open: %s, lcp up %d, auth done %d, ipcp %d/%d\n",
	       e ? "failed" : "ok", P.lcpUp, P.authDone, P.ipcpAcked,
	       P.ipcpOursAcked);
	CHECK(!e);
	CHECK(P.lcpUp && P.authDone && P.ipcpAcked && P.ipcpOursAcked);
	e = e ? 1 : 0;
    } else {
	HostAddr(&to, "10.0.0.1", 1);
	if (mode == M_MODEM_ADDR)
	    HostAddrPhone(&to, "10.0.0.1", 1, "5551234");
	e = F(OpenFn, E_OPENMEDIUM)(&to.a, 1800);
	/* (without authentication the peer's request may come before the client
	 * is ready: its restart timer asks again) */
	for (i = 0; i < 300 && !P.ipcpAcked; i++)
	    TimerSleep(1);
	printf("   open: %d, lcp up %d, auth done %d, ipcp %d/%d\n", e, P.lcpUp,
	       P.authDone, P.ipcpAcked, P.ipcpOursAcked);
	CHECK(e == SE_NORMAL);
	CHECK(P.lcpUp && P.authDone && P.ipcpAcked && P.ipcpOursAcked);
    }
    if (e == SE_NORMAL && normal) {
	Udp();
	Tcp();
	/* the counters: what went out and came back (the peer mirrors) */
	TimerSleep(20);
	printf("   bytes: sent %lu, received %lu, peer saw %d\n",
	       IdCall(PPP_ID_GET_BYTES_SENT, NULL),
	       IdCall(PPP_ID_GET_BYTES_RECEIVED, NULL), mirrorBytes);
	CHECK(IdCall(PPP_ID_GET_BYTES_SENT, NULL) == (unsigned long) mirrorBytes);
	CHECK(IdCall(PPP_ID_GET_BYTES_RECEIVED, NULL) ==
	      (unsigned long) mirrorBytes);
	printf("   compressed: %d in, %d out, resets %d\n", P.compIn, P.compOut,
	       P.ccpResets);
	if (peerCcp)
	    CHECK(P.ccpAcked && P.ccpOursAcked && P.compIn > 5 &&
		  P.compOut > 5 && !P.badFrames);
	else
	    CHECK(!P.compIn && !P.compOut);
    }
    CHECK(IdCall(PPP_ID_GET_BAUD_RATE, &ax) == (modem ? 4800 : 9600));
    if (normal || mode == M_MODEM_ADDR) {
	e = F(CloseMediumFn, E_CLOSEMEDIUM)("tcpip", &mau, 1);
	printf("   close medium: %d, terminate requests %d\n", e, P.termReq);
	CHECK(e == 0);
    } else {
	/* the dialup application ends the call */
	(void) IdCall(PPP_ID_FORCE_DISCONNECT, NULL);
	printf("   forced disconnect, terminate requests %d\n", P.termReq);
    }
    for (i = 0; i < 100 && !P.termReq; i++)
	TimerSleep(3);
    CHECK(P.termReq >= 1);
    if (modem) {
	/* the call is ended: +++ and ATH0 (the modem driver's hangup) */
	for (i = 0; i < 300 && !mHangups; i++)
	    TimerSleep(3);
	printf("   modem: dials %d (%s), resets %d, factory %d, escapes %d, hangups %d, inits %s\n",
	       mDials, mDial, mResets, mFactory, mEscapes, mHangups, mInits);
	CHECK(mDials == 1 && !strcmp(mDial, "5551234"));
	CHECK(mResets >= 1 && mFactory >= 1 && mEscapes == 1 && mHangups == 1);
	CHECK(strstr(mInits, "+TESTINIT") != NULL);
	if (mode == M_MODEM_ACC)
	    CHECK(strstr(mInits, "X3") != NULL);
    }
    for (i = 0; i < 100; i++) {
	Drain();
	if (nNotices && notices[nNotices - 1] == PPP_STATUS_CLOSED)
	    break;
	TimerSleep(3);
    }
    printf("   notifications:");
    for (i = 0; i < nNotices; i++)
	printf(" %04x", notices[i]);
    printf("\n");
    {
	static const int open[] = { PPP_STATUS_CONNECTING, PPP_STATUS_OPEN,
				    PPP_STATUS_CLOSING, PPP_STATUS_CLOSED };
	static const int act[] = { PPP_STATUS_OPENING, PPP_STATUS_CONNECTING,
				   PPP_STATUS_OPEN, PPP_STATUS_CLOSED };
	static const int dial[] = { PPP_STATUS_DIALING, PPP_STATUS_CONNECTING,
				    PPP_STATUS_OPEN, PPP_STATUS_CLOSING,
				    PPP_STATUS_CLOSED };

	if (modem)
	    CHECK(SawInOrder(dial, 5));
	else
	    CHECK(SawInOrder(mode == M_PASSIVE ? act : open, 4));
    }
    accpnt = savedAccpnt;
}

int main(int argc, char **argv)
{
    char *slash, name[64], ini[300];
    GeodeLoadError e;
    GeodeHandle lib, ansic, ap;
    struct termios t;
    int slave, i;
    MemHandle none;
    typedef word CreateAp(word, int);
    typedef unsigned char SetStr(word, const char *, const char *);
    typedef void CommitFn(void);

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    trace = getenv("PPP_TRACE") != NULL;
    (void) none;
    if (openpty(&master, &slave, name, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    (void) fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK);

    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "PPPSOCKTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/SOCKET/ppp.geo", ppp_geode, ppp_geode_size);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/modem.geo", modem_geode, modem_geode_size);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    sprintf(ini, "%s%cgeos.ini", top, sep);
    remove(ini);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteStringSection("socket", "domains", "tcpip");
    InitFileWriteInteger("socket", "driverCloseDelay", 120);
    InitFileWriteString("tcpip", "driver", "tcpip.geo");
    InitFileWriteInteger("tcpip", "driverType", 0);
    InitFileWriteString("tcpip", "link", "ppp.geo");
    /* the driver asks for Predictor 1 (a peer without CCP rejects it) */
    InitFileWriteString("ppp", "compess", "true");	/* (the key, as the driver spells it) */
    InitFileWriteInteger("ppp", "predictor", 1);
    InitFileWriteString("serial", "device1", name);
    InitFileWriteString("services", "modemInit", "+TESTINIT");
    {
	char none3[80];

	sprintf(none3, "%s.none", name);
	InitFileWriteString("serial", "device3", none3);
    }
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    CHECK(GeodeUseLibrary("config.geo", 0, 0, &e) != 0);
    /* an access point with the user and the secret the peer wants */
    ap = GeodeUseLibrary("accpnt.geo", 0, 0, &e);
    CHECK(ap != 0);
    if (ap) {
	void *create = ProcGetLibraryEntry(ap, 0);
	void *setstr = ProcGetLibraryEntry(ap, 3);
	void *commit = ProcGetLibraryEntry(ap, 10);

	accpnt = ((CreateAp *) create)(0, 1);
	CHECK(accpnt != 0);
	((SetStr *) setstr)(accpnt, (const char *) 0, "ppp test");
	((SetStr *) setstr)(accpnt, (const char *) 4, "alice");
	((SetStr *) setstr)(accpnt, (const char *) 6, "wonderland");
	/* one with a phone number and a modem init string: a modem call */
	accpntModem = ((CreateAp *) create)(0, 1);
	CHECK(accpntModem != 0);
	((SetStr *) setstr)(accpntModem, (const char *) 0, "ppp modem");
	((SetStr *) setstr)(accpntModem, (const char *) 2, "5551234");
	((SetStr *) setstr)(accpntModem, (const char *) 0x1a, "X3");
	((SetStr *) setstr)(accpntModem, (const char *) 4, "alice");
	((SetStr *) setstr)(accpntModem, (const char *) 6, "wonderland");
	((CommitFn *) commit)();
    }
    lib = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("socket.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    CHECK(fn[E_REGISTER] && fn[E_CREATE] && fn[E_RECV] && fn[E_INTERRUPT]);
    gq = GeodeAllocQueue();
    CHECK(GCNListAdd(ConstructOptr(gq, 0), MANUFACTURER_ID_GEOWORKS,
		     GCNSLT_PPP_STATUS_NOTIFICATIONS));
    FileSetStandardPath(SP_TOP);
    memset(&P, 0, sizeof(P));
    peerIp = Mirror;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, PeerThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    Session("pap", PROTO_PAP, 0, M_NORMAL);
    Session("chap", PROTO_CHAP, 0, M_NORMAL);
    Session("mschap", PROTO_CHAP, 1, M_NORMAL);
    peerCcp = 1;
    Session("ccp", PROTO_PAP, 0, M_NORMAL);
    peerCcp = 0;
    Session("force", PROTO_CHAP, 0, M_FORCE);
    Session("passive", 0, 0, M_PASSIVE);
    Session("modem", 0, 0, M_MODEM_ADDR);
    Session("modem-accpnt", PROTO_PAP, 0, M_MODEM_ACC);
    if (pppDr)
	GeodeFreeDriver(pppDr);
    peerStop = 1;
    TimerSleep(5);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
