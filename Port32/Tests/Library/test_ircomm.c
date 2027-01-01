/*
 * test_ircomm.c -- the IrCOMM driver (Driver/Stream/IrCOMM, ircomm.geo;
 * Port32/ABI.md 13ii): a serial port whose line is an IrCOMM connection
 * over TinyTP, over the IrLMP library and the IRLAP driver, whose serial
 * line is a pseudo terminal.  The peer is a station of the IRLAP driver
 * on the other end of the pty, driven by the test through the control
 * hook of the driver, and the test is its IrLMP and TinyTP layer: it
 * answers the discovery, the IAS queries and the connection, reads the
 * packets of the port, sends data and control parameters (as in
 * test_irport.c).  The driver blocks the thread that opens or closes the
 * port, so those calls run on a thread of their own while the test ticks
 * the peer.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>
#include <chunkarr.h>
#include <initfile.h>
#include <driver.h>
#include <geosdriver.h>
#include <streamC.h>
#include <Internal/socketDr.h>
#include <Internal/streamDr.h>
#include <Internal/strDrInt.h>

#define IRCOMM_PROTO_MAJOR	4	/* SERIAL_PROTO_MAJOR (the driver is 4.5) */
#include <thread.h>
#include <sem.h>
#include <geode.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <termios.h>
#include <unistd.h>
#include <stdint.h>

#include "irlapInt.h"
#include "irlapCtl.h"
#include "irlapNative.h"

extern const unsigned char irlmp_geode[], irlap_geode[], ansic_geode[],
    math_geode[], ui_geode[], config_geode[], color_geode[], stream_geode[],
    serial_geode[], netutils_geode[], ircomm_geode[];
extern const unsigned long irlmp_geode_size, irlap_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, stream_geode_size, serial_geode_size,
    netutils_geode_size, ircomm_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverStrategy *irlap, *ircomm;
static int ptySlave, ptyMaster;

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

static void Call(IrlapCtl *c)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_farPtr = c;
    irlap(IRLAP_CONTROL, &r);
}

/* ---- the peer: a station on the master side of the pty ---- */

typedef struct {
    int nConnInd, nConnConf, nDisc, nData, nUnit, lastCondition;
    unsigned long indDev, libDev;
    unsigned char rx[4000];
    int rxLen;
} Node;
static Node b;

static void EnvIndicate(void *ctx, const IrlapIndication *ind)
{
    Node *n = ctx;

    if (ind->type == NII_CONNECT_INDICATION || ind->type == NII_CONNECT_CONFIRMATION) {
	if (ind->type == NII_CONNECT_INDICATION) {
	    n->nConnInd++;
	    n->libDev = ind->devAddr;	/* the library's address */
	}
	else
	    n->nConnConf++;
	n->indDev = ind->devAddr;
    } else if (ind->type == NII_DISCONNECT_INDICATION) {
	n->nDisc++;
	n->lastCondition = ind->condition;
    } else if (ind->type == NII_DATA_INDICATION || ind->type == NII_UNITDATA_INDICATION) {
	if (ind->type == NII_DATA_INDICATION)
	    n->nData++;
	else
	    n->nUnit++;
	if (n->rxLen + ind->dataSize <= (int) sizeof(n->rx)) {
	    memcpy(n->rx + n->rxLen, ind->data, ind->dataSize);
	    n->rxLen += ind->dataSize;
	}
    }
}

static int HostWrite(void *ctx, const byte *buf, word len)
{
    word at = 0;
    int spins = 0;

    (void) ctx;
    while (at < len && spins < 100000) {
	ssize_t n = write(ptyMaster, buf + at, len - at);

	if (n > 0)
	    at = (word) (at + n);
	else
	    spins++;
    }
    return at == len ? 0 : -1;
}

static int HostRead(void *ctx, byte *buf, word max)
{
    ssize_t n = read(ptyMaster, buf, max);

    (void) ctx;
    return n > 0 ? (int) n : 0;
}

static void *pb;
static IrlapStation *sb;

static IrlapStation *PortStation(void *port)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_STATION;
    c.p[0] = port;
    Call(&c);
    return c.p[3];
}

static void StationPost(IrlapStation *st, unsigned code, unsigned cx,
			const void *data, int len)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_ST_LOCAL_DATA;
    c.p[0] = st;
    c.n[0] = code;
    c.n[1] = cx;
    c.p[1] = (void *) data;
    c.n[3] = len;
    Call(&c);
}

/* the peer's port is ticked while the test waits */
#define WAIT(cond) \
    do { int n_; for (n_ = 0; n_ < 400 && !(cond); n_++) { \
	IrlapCtl c_; memset(&c_, 0, sizeof(c_)); c_.op = IRC_PORT_TICK; \
	c_.p[0] = pb; Call(&c_); TimerSleep(1); } } while (0)

/* ---- the port ---- */

static void (*workFn)(void);


/* run fn on a thread of its own; Finish waits for it, ticking the peer */
static volatile int working;

static word WorkerMain(word v)
{
    (void) v;
    workFn();
    working = 0;
    return 0;
}

static void Start(void (*fn)(void))
{
    workFn = fn;
    working = 1;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, WorkerMain, 4096,
		       GeodeGetProcessHandle()) != 0);
}

#define Finish() WAIT(!working)

static Boolean Port(word function, dword ax, dword bx, dword cx, void *ds,
		    DriverRegs *out)
{
    DriverRegs r;
    Boolean c;

    memset(&r, 0, sizeof(r));
    r.DR_ax = ax;
    r.DR_bx = bx;
    r.DR_cx = cx;
    r.DR_dsSi = ds;
    c = ircomm(function, &r);
    if (out)
	*out = r;
    return c;
}
static void SendPdu(const unsigned char *pdu, int n)
{
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DATA, n, pdu, n);
}

static int RxIs(const unsigned char *want, int n)
{
    int ok = b.rxLen == n && memcmp(b.rx, want, n) == 0, i;

    if (!ok) {
	printf("  rx %d bytes:", b.rxLen);
	for (i = 0; i < b.rxLen && i < 40; i++)
	    printf(" %02x", b.rx[i]);
	printf("\n  want %d bytes:", n);
	for (i = 0; i < n && i < 40; i++)
	    printf(" %02x", want[i]);
	printf("\n");
    }
    return ok;
}

static void Quiet(void)
{
    int k;

    for (k = 0; k < 150; k++) {
	IrlapCtl c_;

	memset(&c_, 0, sizeof(c_));
	c_.op = IRC_PORT_TICK;
	c_.p[0] = pb;
	Call(&c_);
	TimerSleep(1);
    }
}

/* the library connects to the IAS of the peer: IRLAP, then IrLMP; the
 * source LSAP of the library */
static unsigned char iasSrc;

static void PeerAcceptIas(void)
{
    IrlapQos q;
    unsigned char pdu[4];

    b.rxLen = 0;
    WAIT(b.nConnInd >= 1);
    CHECK(b.nConnInd >= 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.rxLen >= 4);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x80 && b.rx[2] == 0x01 &&
	  b.rx[3] == 0x00);
    iasSrc = b.rx[1];
    b.rxLen = 0;
    pdu[0] = (unsigned char) (iasSrc | 0x80);
    pdu[1] = 0x00;
    pdu[2] = 0x81;
    pdu[3] = 0x00;
    SendPdu(pdu, 4);
}

/* the library's GetValueByClass request, as the peer gets it: class and
 * attribute (length byte and name each) */
static int PeerGetRequest(const unsigned char *class_, const unsigned char *attr)
{
    unsigned char want[200];
    int n = 0;

    want[n++] = 0x00;
    want[n++] = iasSrc;
    want[n++] = 0x84;
    memcpy(want + n, class_, class_[0] + 1);
    n += class_[0] + 1;
    memcpy(want + n, attr, attr[0] + 1);
    n += attr[0] + 1;
    WAIT(b.rxLen >= n);
    TimerSleep(10);
    {
	int ok = RxIs(want, n);

	b.rxLen = 0;
	return ok;
    }
}

/* an answer: the return code, and (for 0) one integer value */
static void PeerIasAnswer(unsigned char code, unsigned long value)
{
    unsigned char pdu[24];
    int n = 0;

    pdu[n++] = iasSrc;
    pdu[n++] = 0x00;
    pdu[n++] = 0x84;
    pdu[n++] = code;
    if (code == 0) {
	pdu[n++] = 0; pdu[n++] = 1;		/* one value */
	pdu[n++] = 0; pdu[n++] = 7;		/* the object id */
	pdu[n++] = 1;				/* an integer */
	pdu[n++] = (unsigned char) (value >> 24);
	pdu[n++] = (unsigned char) (value >> 16);
	pdu[n++] = (unsigned char) (value >> 8);
	pdu[n++] = (unsigned char) value;
    }
    SendPdu(pdu, n);
}
/* the library disconnects from the IAS: the Disconnect PDU, and IRLAP if
 * it was the only connection */
static void PeerIasDisconnect(int irlapToo)
{
    unsigned char w[4];

    WAIT(b.rxLen >= 4);
    w[0] = 0x80;
    w[1] = iasSrc;
    w[2] = 0x02;
    w[3] = 0x01;
    CHECK(RxIs(w, 4));
    b.rxLen = 0;
    if (irlapToo) {
	WAIT(b.nDisc >= 1);
	CHECK(b.nDisc >= 1);
    }
}

#include <Internal/serialDrFn.h>
#include <serialDr.h>

/* the peer: a device with an IrCOMM service (the second hint byte) */
static void PeerInfo(void)
{
    byte *info = sb->IS_discoveryXIDFrame.IDXF_discoveryInfo;

    memset(info, 0, NIR_DISCOVERY_INFO_SIZE);
    info[0] = 0x80;			/* IDSA_EXTENDED */
    info[1] = 0x04;			/* IDSB_IRCOMM */
}

static const unsigned char ircommQuery[] = {
    0x0b, 'I', 'r', 'D', 'A', ':', 'I', 'r', 'C', 'O', 'M', 'M',
    0x13, 'I', 'r', 'D', 'A', ':', 'T', 'i', 'n', 'y', 'T', 'P', ':', 'L',
    's', 'a', 'p', 'S', 'e', 'l'
};

#define PEER_LSAP	0x14		/* the IrCOMM service of the peer */

static unsigned char libLsap;		/* the port's LSAP */

static word openBx;			/* the unit of the open: 0 or passive */
static volatile Boolean openFailed;
static volatile word openError, unit;

static void OpenWork(void)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_bx = openBx;
    r.DR_cx = 256;			/* the input buffer */
    r.DR_dx = 300;			/* the output buffer */
    openFailed = ircomm(DR_STREAM_OPEN, &r);
    openError = (word) r.DR_ax;
    unit = (word) r.DR_bx;
}

static volatile word closeHow;
static volatile Boolean closeDone;

static void CloseWork(void)
{
    (void) Port(DR_STREAM_CLOSE, closeHow, unit, 0, NULL, NULL);
    closeDone = TRUE;
}

/* is the PDU in what the peer got (the order of two is not fixed) */
static int HasPdu(const unsigned char *pdu, int n)
{
    int i;

    for (i = 0; i + n <= b.rxLen; i++)
	if (memcmp(b.rx + i, pdu, n) == 0)
	    return 1;
    return 0;
}

/* the peer's port is ticked for n ticks */
static void Settle(int n)
{
    int k;

    for (k = 0; k < n; k++) {
	IrlapCtl c_;

	memset(&c_, 0, sizeof(c_));
	c_.op = IRC_PORT_TICK;
	c_.p[0] = pb;
	Call(&c_);
	TimerSleep(1);
    }
}

static void Dump(const char *what)
{
    int i;

    printf("  %s: rx %d bytes:", what, b.rxLen);
    for (i = 0; i < b.rxLen && i < 80; i++)
	printf(" %02x", b.rx[i]);
    printf("\n");
}

/* a PDU of the peer to the port: the TinyTP byte (credit), then the
 * control length, the control parameters and the data */
static void PeerData(unsigned char credit, const unsigned char *ctl,
		     int clen, const void *data, int n)
{
    unsigned char pdu[200];
    int k = 0;

    pdu[k++] = libLsap;
    pdu[k++] = PEER_LSAP;
    pdu[k++] = credit;
    pdu[k++] = (unsigned char) clen;
    memcpy(pdu + k, ctl, clen);
    k += clen;
    memcpy(pdu + k, data, n);
    k += n;
    SendPdu(pdu, k);
}

/* the peer waits for a PDU of the port to it: the control packet of
 * these parameters */
static int PeerGotControl(const unsigned char *ctl, int clen)
{
    unsigned char want[40];
    int k = 0, ok;

    want[k++] = PEER_LSAP;
    want[k++] = libLsap;
    want[k++] = 0x00;			/* no credit */
    want[k++] = (unsigned char) clen;
    memcpy(want + k, ctl, clen);
    k += clen;
    WAIT(HasPdu(want, k));
    ok = HasPdu(want, k);
    if (!ok)
	Dump("control missing");
    return ok;
}

/*
 * OpenActive: the port opens: discovery, the IAS (the LSAP of the
 * service), the TinyTP connection, whose confirmation has the control
 * parameters in confirm (clen bytes), the credit the peer gives and the
 * line settings
 */
static void OpenActive(const unsigned char *confirm, int clen)
{
    unsigned char pdu[64];
    int k = 0;
    static const unsigned char dte[] = { 0x20, 0x01, 0x0f };
    unsigned char want[8];

    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    openBx = 0;
    Start(OpenWork);
    PeerAcceptIas();
    CHECK(PeerGetRequest(ircommQuery, ircommQuery + 12));
    PeerIasAnswer(0, PEER_LSAP);
    /* the connection to the LSAP: TinyTP, no initial credit, no data but
     * the control length */
    WAIT(b.rxLen >= 6);
    TimerSleep(5);
    if (!(b.rxLen == 6 && b.rx[0] == (0x80 | PEER_LSAP) && b.rx[2] == 0x01 &&
	  b.rx[3] == 0x00 && b.rx[4] == 0x00 && b.rx[5] == 0x00))
	Dump("connect");
    CHECK(b.rxLen == 6 && b.rx[0] == (0x80 | PEER_LSAP) && b.rx[2] == 0x01 &&
	  b.rx[3] == 0x00 && b.rx[4] == 0x00 && b.rx[5] == 0x00);
    libLsap = b.rx[1];
    b.rxLen = 0;
    /* the confirmation: the credit 5, the control parameters */
    pdu[k++] = (unsigned char) (libLsap | 0x80);
    pdu[k++] = PEER_LSAP;
    pdu[k++] = 0x81;
    pdu[k++] = 0x00;
    pdu[k++] = 0x05;
    pdu[k++] = (unsigned char) clen;
    memcpy(pdu + k, confirm, clen);
    k += clen;
    SendPdu(pdu, k);
    /* what the port sent: the credit for what the stream holds (4096 in
     * packets of 64), the disconnect from the IAS, and the line settings
     * as a packet of their own */
    WAIT(b.rxLen >= 3 + 4 + 7);
    TimerSleep(10);
    Finish();
    CHECK(!working);
    {
	unsigned char dis[4] = { 0x80, 0, 0x02, 0x01 };

	dis[1] = iasSrc;
	CHECK(HasPdu(dis, 4));
    }
    want[0] = PEER_LSAP;
    want[1] = libLsap;
    want[2] = 64;
    CHECK(HasPdu(want, 3));
    CHECK(PeerGotControl(dte, 3));
}

/* the port reads what the peer sends */
static int ReadPort(void *buf, int n)
{
    DriverRegs r;

    if (Port(DR_STREAM_READ, STREAM_NO_BLOCK, 0, n, buf, &r))
	return -1;
    return (int) r.DR_cx;
}

/* the bytes in the input stream */
static int InBytes(void)
{
    DriverRegs r;

    if (Port(DR_STREAM_QUERY, STREAM_READ, 0, 0, NULL, &r))
	return -1;
    return (int) (word) r.DR_ax;
}

static volatile word modemCalls, lastModem;

static void _pascal ModemNotify(word data, word value, word side)
{
    (void) data;
    (void) side;
    modemCalls++;
    lastModem = value;
}

static word keepClient;
static int (*regFn)(unsigned char *, word, void (*)(word, word, word, void *, word), word *);
static void (*unregFn)(word);

static void KeepCb(word client, word type, word extra, void *data, word status)
{
    (void) client; (void) type; (void) extra; (void) data; (void) status;
}

static void ScenarioPassive(void);

static void Scenario(void)
{
    static unsigned char data[300], buf[300];
    int i;
    DriverRegs r;
    /* the confirmation's control parameters: 9 wire, 19200 bps, 7 bits
     * with even parity */
    static const unsigned char confirm[] = {
	0x00, 0x01, 0x04,
	0x10, 0x04, 0x00, 0x00, 0x4b, 0x00,
	0x11, 0x01, 0x1a
    };

    for (i = 0; i < (int) sizeof(data); i++)
	data[i] = (unsigned char) (i * 7 + 3);
    {
	/* the serial driver set the line: raw again (the frames have any
	 * byte) */
	struct termios t2;

	tcgetattr(ptySlave, &t2);
	cfmakeraw(&t2);
	tcsetattr(ptySlave, TCSANOW, &t2);
    }

    /* no device with IrCOMM: the peer is a printer only */
    {
	byte *info = sb->IS_discoveryXIDFrame.IDXF_discoveryInfo;

	memset(info, 0, NIR_DISCOVERY_INFO_SIZE);
	info[0] = 0x08;
    }
    Quiet();
    openBx = 0;
    b.nConnInd = 0;
    Start(OpenWork);
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    CHECK(b.nConnInd == 0);
    PeerInfo();

    /* the IAS knows nothing: six queries fail */
    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    Start(OpenWork);
    PeerAcceptIas();
    for (i = 0; i < 6; i++) {
	CHECK(PeerGetRequest(ircommQuery, ircommQuery + 12));
	PeerIasAnswer(1, 0);			/* no such class */
    }
    PeerIasDisconnect(1);
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    TimerSleep(30);

    /* the peer refuses the connection (the asm waits for ever) */
    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    Start(OpenWork);
    PeerAcceptIas();
    CHECK(PeerGetRequest(ircommQuery, ircommQuery + 12));
    PeerIasAnswer(0, PEER_LSAP);
    WAIT(b.rxLen >= 6);
    CHECK(b.rxLen == 6 && b.rx[0] == (0x80 | PEER_LSAP) && b.rx[2] == 0x01);
    libLsap = b.rx[1];
    b.rxLen = 0;
    {
	unsigned char pdu[4];

	pdu[0] = (unsigned char) (libLsap | 0x80);
	pdu[1] = PEER_LSAP;
	pdu[2] = 0x02;				/* Disconnect */
	pdu[3] = 0x01;
	SendPdu(pdu, 4);
    }
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    WAIT(b.nDisc >= 1);
    b.rxLen = 0;
    TimerSleep(30);

    /* the port opens */
    OpenActive(confirm, sizeof(confirm));
    CHECK(!openFailed);
    {
	DriverRegs mr;
	unsigned char pdu[8], want[260];
	int n;

	/* the parameters of the confirmation: 19200 bps, 7 bits, even */
	CHECK(!Port(DR_SERIAL_GET_FORMAT, 0, 0, 0, NULL, &r));
	CHECK((r.DR_ax & 0xff) == 0x1a && ((r.DR_ax >> 8) & 0xff) == SM_COOKED);
	CHECK((word) r.DR_cx == SB_19200);

	/* the peer gives credit for the data that follow */
	pdu[0] = libLsap;
	pdu[1] = PEER_LSAP;
	pdu[2] = 20;
	SendPdu(pdu, 3);
	TimerSleep(10);

	/* a little data: sent after the flush time */
	b.rxLen = 0;
	CHECK(!Port(DR_STREAM_WRITE, STREAM_BLOCK, 0, 5, "hello", &r) &&
	      r.DR_cx == 5);
	WAIT(b.rxLen >= 9);
	TimerSleep(10);
	{
	    unsigned char w[9] = { PEER_LSAP, 0, 0, 0, 'h', 'e', 'l', 'l',
				   'o' };

	    w[1] = libLsap;
	    if (!(b.rxLen == 9 && memcmp(b.rx, w, 9) == 0))
		Dump("hello");
	    CHECK(b.rxLen == 9 && memcmp(b.rx, w, 9) == 0);
	}
	b.rxLen = 0;

	/* 200 bytes: three packets of 58 bytes at once (the packet is 64
	 * bytes: the TinyTP byte, the header and the control length), the
	 * 26 left after the flush time */
	CHECK(!Port(DR_STREAM_WRITE, STREAM_BLOCK, 0, 200, data, &r) &&
	      r.DR_cx == 200);
	WAIT(b.rxLen >= 3 * 64 + 32);
	TimerSleep(10);
	n = 0;
	for (i = 0; i < 4; i++) {
	    int len = i < 3 ? 58 : 26;

	    want[n++] = PEER_LSAP;
	    want[n++] = libLsap;
	    want[n++] = 0;
	    want[n++] = 0;
	    memcpy(want + n, data + 58 * i, len);
	    n += len;
	}
	if (!(b.rxLen == n && memcmp(b.rx, want, n) == 0))
	    Dump("200 bytes");
	CHECK(b.rxLen == n && memcmp(b.rx, want, n) == 0);
	b.rxLen = 0;

	/* the peer sends data: they are in the stream, and the credit goes
	 * back once the application has read them */
	PeerData(0, NULL, 0, "world", 5);
	WAIT(InBytes() >= 5);
	CHECK(!Port(DR_STREAM_QUERY, STREAM_READ, 0, 0, NULL, &r) &&
	      (word) r.DR_ax == 5);
	CHECK(ReadPort(buf, 5) == 5 && memcmp(buf, "world", 5) == 0);
	WAIT(b.rxLen >= 3);
	TimerSleep(5);
	want[0] = PEER_LSAP;
	want[1] = libLsap;
	want[2] = 1;
	if (!HasPdu(want, 3))
	    Dump("credit");
	CHECK(HasPdu(want, 3));
	b.rxLen = 0;
	/* and a read of a byte */
	PeerData(0, NULL, 0, "x", 1);
	WAIT(InBytes() >= 1);
	CHECK(!Port(DR_STREAM_READ_BYTE, STREAM_NO_BLOCK, 0, 0, NULL, &r) &&
	      (r.DR_ax & 0xff) == 'x');

	/* the modem notifier is told at once, and the peer's DTE settings
	 * (RTS and DTR as they are, both changed) later */
	memset(&mr, 0, sizeof(mr));
	mr.DR_ax = (SNE_MODEM << SNT_EVENT_OFFSET) | SNM_ROUTINE;
	mr.DR_bp = 0;
	mr.DR_farPtr = (void *) ModemNotify;
	CHECK(!ircomm(DR_STREAM_SET_NOTIFY, &mr));
	CHECK(modemCalls == 1);
	{
	    static const unsigned char dtePar[] = { 0x20, 0x01, 0x0f };

	    PeerData(0, dtePar, 3, NULL, 0);
	    WAIT(modemCalls >= 2);
	    CHECK(modemCalls == 2 && lastModem == 0x33);
	}
	{
	    static const unsigned char dcePar[] = { 0x21, 0x01, 0xf0 };

	    PeerData(0, dcePar, 3, NULL, 0);
	    WAIT(modemCalls >= 3);
	    CHECK(modemCalls == 3 && lastModem == 0xf0);
	}
	/* a line break of the peer is an error of the input stream */
	{
	    static const unsigned char brk[] = { 0x16, 0x01, 0x02 };

	    PeerData(0, brk, 3, NULL, 0);
	    Settle(15);
	    TimerSleep(10);
	    CHECK(!Port(DR_STREAM_GET_ERROR, STREAM_READ, 0, 0, NULL, &r));
	    CHECK((word) r.DR_ax == SERIAL_ERROR_BREAK);
	}
	/* control parameters and data in one packet: the data count */
	{
	    static const unsigned char rate[] = {
		0x10, 0x04, 0x00, 0x00, 0x25, 0x80,	/* 9600 */
		0x11, 0x01, 0x03		/* 8 bits, no parity */
	    };

	    PeerData(0, rate, sizeof(rate), "abc", 3);
	    WAIT(InBytes() >= 3);
	    CHECK(ReadPort(buf, 10) == 3 && memcmp(buf, "abc", 3) == 0);
	    CHECK(!Port(DR_SERIAL_GET_FORMAT, 0, 0, 0, NULL, &r));
	    CHECK((r.DR_ax & 0xff) == 0x03 && (word) r.DR_cx == SB_9600);
	}
	/* the peer polls: our DTE setting */
	{
	    static const unsigned char poll[] = { 0x22, 0x00 };
	    static const unsigned char dteNow[] = { 0x20, 0x01, 0x0f };

	    b.rxLen = 0;
	    PeerData(0, poll, 2, NULL, 0);
	    CHECK(PeerGotControl(dteNow, 3));
	}

	/* DTR on, RTS off: the setting says so, and what changed */
	{
	    static const unsigned char dte2[] = { 0x20, 0x01, 0x05 };

	    b.rxLen = 0;
	    CHECK(!Port(DR_SERIAL_SET_MODEM, SMC_DTR, 0, 0, NULL, NULL));
	    CHECK(PeerGotControl(dte2, 3));
	    CHECK(!Port(DR_SERIAL_GET_MODEM, 0, 0, 0, NULL, &r) &&
		  (r.DR_ax & 0xff) == SMC_DTR);
	}
	/* a new format: the service type, the format, the rate (big
	 * endian) */
	{
	    static const unsigned char fmt[] = {
		0x00, 0x01, 0x04, 0x11, 0x01, 0x1b, 0x10, 0x04, 0x00, 0x00,
		0x25, 0x80
	    };

	    b.rxLen = 0;
	    CHECK(!Port(DR_SERIAL_SET_FORMAT, 0x1b | (SM_COOKED << 8), 0,
			SB_9600, NULL, NULL));
	    CHECK(PeerGotControl(fmt, 12));
	    CHECK(!Port(DR_SERIAL_GET_FORMAT, 0, 0, 0, NULL, &r));
	    CHECK((r.DR_ax & 0xff) == 0x1b && (word) r.DR_cx == SB_9600);
	}
	/* software flow control both ways */
	{
	    static const unsigned char fc[] = { 0x12, 0x01, 0x03 };

	    b.rxLen = 0;
	    CHECK(!Port(DR_SERIAL_SET_FLOW_CONTROL, SFC_SOFTWARE, 0,
			SMC_RTS | (SMS_CTS << 8), NULL, NULL));
	    CHECK(PeerGotControl(fc, 3));
	}
	/* the port is a DCE now: the DCE settings */
	{
	    static const unsigned char dceNow[] = { 0x21, 0x01, 0xff };

	    b.rxLen = 0;
	    CHECK(!Port(DR_SERIAL_SET_ROLE, SR_DCE, 0, 0, NULL, NULL));
	    CHECK(PeerGotControl(dceNow, 3));
	    CHECK(!Port(DR_SERIAL_SET_ROLE, SR_DTE, 0, 0, NULL, NULL));
	    Settle(15);
	    TimerSleep(10);
	}

	/* the rest goes out on closing, then the connection ends */
	b.rxLen = 0;
	CHECK(!Port(DR_STREAM_WRITE, STREAM_BLOCK, 0, 3, "end", &r) &&
	      r.DR_cx == 3);
	closeHow = (word) STREAM_LINGER;
	closeDone = FALSE;
	Start(CloseWork);
	WAIT(b.rxLen >= 7);
	TimerSleep(10);
	{
	    unsigned char w[7] = { PEER_LSAP, 0, 0, 0, 'e', 'n', 'd' };

	    w[1] = libLsap;
	    CHECK(HasPdu(w, 7));
	}
	Finish();
	CHECK(closeDone);
	WAIT(b.nDisc >= 1);
	{
	    unsigned char w[4] = { 0x94, 0, 0x02, 0x01 };

	    w[1] = libLsap;
	    if (!HasPdu(w, 4))
		Dump("disconnect");
	    CHECK(HasPdu(w, 4));
	}
	TimerSleep(30);
	/* closed: nothing to write to */
	CHECK(Port(DR_STREAM_WRITE, STREAM_BLOCK, 0, 1, data, &r) &&
	      r.DR_ax == STREAM_CLOSED);
    }

    /* the peer ends the connection: the streams are gone, the port closes
     * without anything to send */
    OpenActive(confirm, sizeof(confirm));
    CHECK(!openFailed);
    {
	unsigned char pdu[4];

	b.rxLen = 0;
	pdu[0] = (unsigned char) (libLsap | 0x80);
	pdu[1] = PEER_LSAP;
	pdu[2] = 0x02;
	pdu[3] = 0x01;
	SendPdu(pdu, 4);
	TimerSleep(20);
	Settle(15);
	TimerSleep(20);
	CHECK(Port(DR_STREAM_WRITE, STREAM_BLOCK, 0, 1, data, &r) &&
	      r.DR_ax == STREAM_CLOSED);
	CHECK(Port(DR_STREAM_READ, STREAM_NO_BLOCK, 0, 1, buf, &r) &&
	      r.DR_ax == STREAM_CLOSED);
	closeHow = (word) STREAM_DISCARD;
	closeDone = FALSE;
	Start(CloseWork);
	Finish();
	CHECK(closeDone);
	TimerSleep(30);
    }
    ScenarioPassive();
    CHECK(Port(DR_STREAM_GET_DEVICE_MAP, 0, 0, 0, NULL, &r) == FALSE &&
	  r.DR_ax == (SERIAL_DEVICE_COM1 | SERIAL_DEVICE_COM2 |
		      SERIAL_DEVICE_COM3 | SERIAL_DEVICE_COM4));
}


/*
 * ScenarioPassive: the port opens passive (SERIAL_PASSIVE: IrCommPassiveOpen
 * registers the TinyTP client and puts the service in the IAS), the peer
 * connects over IRLAP, asks the IAS for the LSAP of "IrDA:IrCOMM" and connects
 * to it with the control parameters (the library answers with the credit, the
 * line settings follow), sends data, and the port closes.
 */
static void ScenarioPassive(void)
{
    unsigned char pdu[64];
    static const unsigned char hello[5] = { 'h', 'e', 'l', 'l', 'o' };
    static const unsigned char ctl[] = { 0x00, 0x01, 0x04 };	/* 9 wire */
    unsigned char got[16];
    IrlapQos q;
    int n, k;
    unsigned char lsap;
    DriverRegs r;

    /* the open does not wait for a peer */
    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    openBx = SERIAL_PASSIVE;
    Start(OpenWork);
    Finish();
    CHECK(!working && !openFailed);
    openBx = 0;

    /* IRLAP: the link of the scenarios before is still up (the library is the
     * primary, IrLMP keeps it); when it is down, the peer connects to the
     * address of the library */
    if (sb->IS_state == IMS_NDM) {
	memset(&q, 0, sizeof(q));
	q.QOS_devAddr = b.libDev;
	q.QOS_flags = QOSF_DEFAULT_PARAMS;
	b.nConnConf = 0;
	StationPost(sb, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
	WAIT(b.nConnConf >= 1);
	CHECK(b.nConnConf >= 1);
    }

    /* the IAS of the library: the LSAP of the service (IrLMP Connect to LSAP 0) */
    pdu[0] = 0x80; pdu[1] = 0x0c; pdu[2] = 0x01; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    WAIT(b.rxLen >= 4);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x8c && b.rx[2] == 0x81);
    b.rxLen = 0;
    k = 0;
    pdu[k++] = 0x00; pdu[k++] = 0x0c; pdu[k++] = 0x84;
    memcpy(pdu + k, ircommQuery, sizeof(ircommQuery));
    k += (int) sizeof(ircommQuery);
    SendPdu(pdu, k);
    WAIT(b.rxLen >= 13);
    TimerSleep(10);
    /* return code 0, one object, an integer: the LSAP selector */
    n = b.rxLen;
    CHECK(n == 13 && b.rx[0] == 0x0c && b.rx[1] == 0x00 && b.rx[2] == 0x84 &&
	  b.rx[3] == 0 && b.rx[4] == 0 && b.rx[5] == 1 && b.rx[8] == 1);
    if (n < 13)
	Dump("IAS answer");
    lsap = n >= 13 ? b.rx[12] : 0;
    CHECK(lsap != 0 && lsap < 0x70);
    b.rxLen = 0;
    pdu[0] = 0x80; pdu[1] = 0x0c; pdu[2] = 0x02; pdu[3] = 0x01;
    SendPdu(pdu, 4);			/* no more IAS */
    TimerSleep(10);

    /* connect to the service: TinyTP credit 5, the service type in the
     * control parameters */
    libLsap = lsap;
    b.rxLen = 0;
    k = 0;
    pdu[k++] = (unsigned char) (lsap | 0x80);
    pdu[k++] = PEER_LSAP;
    pdu[k++] = 0x01;
    pdu[k++] = 0x00;
    pdu[k++] = 0x05;
    pdu[k++] = (unsigned char) sizeof(ctl);
    memcpy(pdu + k, ctl, sizeof(ctl));
    k += (int) sizeof(ctl);
    SendPdu(pdu, k);
    WAIT(b.rxLen >= 5);
    TimerSleep(10);
    /* the confirmation to the peer's LSAP (no initial credit: the credit
     * for the input stream follows as a packet of its own, then the line
     * settings) */
    WAIT(b.rxLen >= 5 + 3);
    TimerSleep(10);
    CHECK(b.rxLen >= 5 + 3 && b.rx[0] == (PEER_LSAP | 0x80) &&
	  b.rx[1] == lsap && b.rx[2] == 0x81 && b.rx[3] == 0x00 &&
	  b.rx[4] == 0x00);
    CHECK(b.rxLen >= 8 && b.rx[5] == PEER_LSAP && b.rx[6] == lsap &&
	  b.rx[7] != 0);
    if (b.rxLen < 8 || b.rx[7] == 0)
	Dump("connect response");
    b.rxLen = 0;

    /* data of the peer: the port reads it */
    PeerData(0x00, NULL, 0, hello, 5);
    WAIT(InBytes() >= 5);
    CHECK(InBytes() == 5);
    memset(got, 0, sizeof(got));
    CHECK(ReadPort(got, 5) == 5 && memcmp(got, hello, 5) == 0);
    b.rxLen = 0;

    /* the second open of the same unit is refused while it is open */
    openBx = SERIAL_PASSIVE;
    Start(OpenWork);
    Finish();
    CHECK(openFailed && openError == STREAM_DEVICE_IN_USE);
    openBx = 0;

    /* close: the LSAP is disconnected */
    closeHow = (word) STREAM_DISCARD;
    closeDone = FALSE;
    Start(CloseWork);
    Finish();
    CHECK(closeDone);
    TimerSleep(30);
    CHECK(Port(DR_STREAM_READ, STREAM_NO_BLOCK, 0, 1, got, &r) &&
	  r.DR_ax == STREAM_CLOSED);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv, ansic, drvp;
    char ptyName[128];
    int slave;
    struct termios t;
    IrlapCtl c;
    static IrlapLine lb;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (openpty(&ptyMaster, &slave, ptyName, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    ptySlave = slave;
    (void) fcntl(ptyMaster, F_SETFL, fcntl(ptyMaster, F_GETFL) | O_NONBLOCK);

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
    strcat(top, "IRCOMMT");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/SOCKET/irlap.geo", irlap_geode, irlap_geode_size);
    Put("SYSTEM/irlmp.geo", irlmp_geode, irlmp_geode_size);
    Put("SYSTEM/ircomm.geo", ircomm_geode, ircomm_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteString("serial", "device1", ptyName);
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    FilePushDir();
    CHECK(FileSetCurrentPath(SP_SYSTEM, "socket") != 0);
    drv = GeodeUseDriver("irlap.geo", SOCKET_PROTO_MAJOR, SOCKET_PROTO_MINOR, &e);
    FilePopDir();
    CHECK(drv != 0);
    if (!drv) {
	printf("irlap.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    irlap = DriverStrategyOf(GeodeInfoDriver(drv));
    drvp = GeodeUseDriver("ircomm.geo", IRCOMM_PROTO_MAJOR, 0, &e);
    CHECK(drvp != 0);
    if (!drvp) {
	printf("ircomm.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    ircomm = DriverStrategyOf(GeodeInfoDriver(drvp));
    FileSetStandardPath(SP_TOP);

    /* the peer: a station of the driver on the master side */
    memset(&lb, 0, sizeof(lb));
    lb.write = HostWrite;
    lb.read = HostRead;
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_CREATE;
    c.p[0] = &lb;
    c.p[1] = (void *) EnvIndicate;
    c.p[2] = &b;
    c.n[0] = 0x22222222UL;
    Call(&c);
    pb = c.p[3];
    sb = PortStation(pb);
    CHECK(pb && sb);

    /* a client of the library of the test's own: the library's thread (and
     * with it the IRLAP link) lives as long as one client does */
    {
	GeodeHandle lib;
	unsigned char sel = 0x05;

	FileSetStandardPath(SP_SYSTEM);
	lib = GeodeUseLibrary("irlmp.geo", 0, 0, &e);
	FileSetStandardPath(SP_TOP);

	CHECK(lib != 0);
	if (!lib)
	    return 1;
	regFn = ProcGetLibraryEntry(lib, 38);
	unregFn = ProcGetLibraryEntry(lib, 39);
	CHECK(regFn && unregFn);
	CHECK(regFn(&sel, 1, KeepCb, &keepClient) == 0);
    }

    Scenario();
    unregFn(keepClient);

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pb;
    Call(&c);
    if (fails) {
	printf("%d FAILED\n", fails);
	return 1;
    }
    printf("ircomm: ok\n");
    return 0;
}
