/*
 * test_irport.c -- the IR port driver (Driver/Stream/IRPort, irport.geo;
 * Port32/ABI.md 13ii).  The driver opens a port by discovery of a
 * printer by its nickname, an IAS query for the LSAP of its IrLPT object
 * and a connection to it, over the IrLMP library and the IRLAP driver,
 * whose serial line is a pseudo terminal.  The peer is a station of the
 * IRLAP driver on the other end of the pty, driven by the test through
 * the control hook of the driver, and the test is its IrLMP layer: it
 * answers the discovery, the IAS queries and the connection, reads the
 * packets of the port and ends the connection (as in test_irlmpstack.c).
 * The driver blocks the thread that opens or closes a port, so those
 * calls run on a thread of their own while the test ticks the peer.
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

#define IRPORT_PROTO_MAJOR	4	/* STREAM_PROTO_MAJOR + 1 (irportDr.def) */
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
#include <time.h>

#include "irlapInt.h"
#include "irlapCtl.h"
#include "irlapNative.h"

extern const unsigned char irlmp_geode[], irlap_geode[], ansic_geode[],
    math_geode[], ui_geode[], config_geode[], color_geode[], stream_geode[],
    serial_geode[], netutils_geode[], irport_geode[];
extern const unsigned long irlmp_geode_size, irlap_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, stream_geode_size, serial_geode_size,
    netutils_geode_size, irport_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverStrategy *irlap, *irport;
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
    c = irport(function, &r);
    if (out)
	*out = r;
    return c;
}

static MemHandle nickBlock(const char *name)
{
    MemHandle h = MemAlloc(40, HF_DYNAMIC, HAF_ZERO_INIT | HAF_LOCK);
    byte *p = MemDeref(h);

    p[0] = 0;				/* the character set: ASCII */
    strcpy((char *) p + 1, name);
    MemUnlock(h);
    return h;
}

static MemHandle nick;
static volatile Boolean openFailed;
static volatile word openError, unit;

static void OpenWork(void)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_bx = nick;
    r.DR_dx = 200;
    openFailed = irport(DR_STREAM_OPEN, &r);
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

/* the peer's discovery information: a printer, with the nickname */
static void PeerInfo(byte hint, const char *name)
{
    byte *info = sb->IS_discoveryXIDFrame.IDXF_discoveryInfo;

    memset(info, 0, NIR_DISCOVERY_INFO_SIZE);
    info[0] = hint;
    info[1] = 0;			/* ASCII */
    strcpy((char *) info + 2, name);
}

static const unsigned char irlptQuery[] = {
    5, 'I', 'r', 'L', 'P', 'T',
    0x12, 'I', 'r', 'D', 'A', ':', 'I', 'r', 'L', 'M', 'P', ':', 'L', 's', 'a',
    'p', 'S', 'e', 'l'
};

/* the library connects to the IAS of the peer: IRLAP, then IrLMP; the
 * source LSAP of the library */
static unsigned char iasSrc;

static void PeerAcceptIas(void)
{
    IrlapQos q;
    unsigned char pdu[4];
    struct timespec t0, t1;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    b.rxLen = 0;
    WAIT(b.nConnInd >= 1);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    CHECK(b.nConnInd >= 1);
    if (b.nConnInd < 1)
	printf("  diag: no connect indication after %ld ms; peer saw nUnit %d nData %d nDisc %d (cond %d) nConnConf %d rxLen %d working %d openFailed %d\n",
	       (long) ((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000),
	       b.nUnit, b.nData, b.nDisc, b.lastCondition, b.nConnConf,
	       b.rxLen, (int) working, (int) openFailed);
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

static unsigned char lptSrc;

/* a normal open of a port: the discovery, the IAS (with the answers
 * given: attrFails answers "no such attribute" first, once for the
 * misspelled attribute too if 2) and the connection to the LSAP 0x11 */
static void OpenPort(const char *name, int attrFails)
{
    static const unsigned char jetAttr[] = {
	0x12, 'I', 'r', 'D', 'A', ':', 'I', 'r', 'L', 'M', 'P', ':', 'L', 'S',
	'A', 'P', 'S', 'e', 'l'
    };
    unsigned char pdu[4];
    unsigned char want[4];

    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    nick = nickBlock(name);
    Start(OpenWork);
    PeerAcceptIas();
    CHECK(PeerGetRequest(irlptQuery, irlptQuery + 6));
    if (attrFails >= 1) {
	PeerIasAnswer(2, 0);			/* no such attribute */
	CHECK(PeerGetRequest(irlptQuery, jetAttr));
    }
    PeerIasAnswer(0, 0x11);
    /* the connection to the LSAP of the printer: IrLMP only, IRLAP is
     * there */
    WAIT(b.rxLen >= 4);
    want[0] = 0x91;
    want[2] = 0x01;
    want[3] = 0x00;
    CHECK(b.rxLen == 4 && b.rx[0] == want[0] && b.rx[2] == want[2] &&
	  b.rx[3] == want[3]);
    lptSrc = b.rx[1];
    b.rxLen = 0;
    pdu[0] = (unsigned char) (lptSrc | 0x80);
    pdu[1] = 0x11;
    pdu[2] = 0x81;
    pdu[3] = 0x00;
    SendPdu(pdu, 4);
    PeerIasDisconnect(0);
    Finish();
    CHECK(!working);
}

static word keepClient;
static int (*regFn)(unsigned char *, word, void (*)(word, word, word, void *, word), word *);
static void (*unregFn)(word);

static void KeepCb(word client, word type, word extra, void *data, word status)
{
    (void) client; (void) type; (void) extra; (void) data; (void) status;
}

static void Scenario(void)
{
    static unsigned char data[300];
    static const unsigned char irlptClass[] = { 5, 'I', 'r', 'L', 'P', 'T' };
    int i;
    DriverRegs r;
    unsigned char pdu[8];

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
    (void) irlptClass;
    PeerInfo(0x08, "Prn1");

    /* the nickname is not there: no device */
    Quiet();
    nick = nickBlock("Other");
    b.nConnInd = 0;
    Start(OpenWork);
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    CHECK(b.nConnInd == 0);
    /* the name is longer than the peer's */
    Quiet();
    nick = nickBlock("Prn1x");
    Start(OpenWork);
    Finish();
    CHECK(openFailed && openError == STREAM_NO_DEVICE);
    /* a device that is no printer */
    PeerInfo(0x04, "Prn1");
    Quiet();
    nick = nickBlock("Prn1");
    Start(OpenWork);
    Finish();
    CHECK(openFailed && openError == STREAM_NO_DEVICE);
    PeerInfo(0x08, "Prn1");

    /* the peer is only served while the test waits (IrlapPortTick from WAIT):
     * a peer that is not served for longer than the discovery (6 slots)
     * answers the XID frames after the library ended it, so the library does
     * not know the printer and the open fails without any connection.  This
     * is what the one i686 failure of the matrix was (a starved test thread,
     * 13ir): the open ends with no device, the peer is in NDM again and the
     * next open works. */
    Quiet();
    nick = nickBlock("Prn1");
    b.rxLen = b.nConnInd = b.nDisc = 0;
    Start(OpenWork);
    TimerSleep(90);			/* 1.5 s without serving the peer */
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    CHECK(b.nConnInd == 0 && b.nDisc == 0);

    /* the IAS knows nothing: three queries fail, then no device and the
     * connection to the IAS is given up (IrLMP and IRLAP) */
    {
	static const unsigned char jetAttr[] = {
	    0x12, 'I', 'r', 'D', 'A', ':', 'I', 'r', 'L', 'M', 'P', ':', 'L',
	    'S', 'A', 'P', 'S', 'e', 'l'
	};
	static const unsigned char ircomm[] = {
	    0x0b, 'I', 'r', 'D', 'A', ':', 'I', 'r', 'C', 'O', 'M', 'M'
	};

	Quiet();
	b.rxLen = b.nConnInd = b.nDisc = 0;
	nick = nickBlock("Prn1");
	Start(OpenWork);
	PeerAcceptIas();
	CHECK(PeerGetRequest(irlptQuery, irlptQuery + 6));
	PeerIasAnswer(1, 0);			/* no such class */
	CHECK(PeerGetRequest(irlptQuery, jetAttr));
	PeerIasAnswer(2, 0);
	CHECK(PeerGetRequest(ircomm, irlptQuery + 6));
	PeerIasAnswer(1, 0);
	PeerIasDisconnect(1);
	Finish();
	CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
	TimerSleep(30);
    }

    /* the printer refuses the connection */
    Quiet();
    b.rxLen = b.nConnInd = b.nDisc = 0;
    nick = nickBlock("Prn1");
    Start(OpenWork);
    PeerAcceptIas();
    CHECK(PeerGetRequest(irlptQuery, irlptQuery + 6));
    PeerIasAnswer(0, 0x11);
    WAIT(b.rxLen >= 4);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x91 && b.rx[2] == 0x01);
    lptSrc = b.rx[1];
    b.rxLen = 0;
    pdu[0] = (unsigned char) (lptSrc | 0x80);
    pdu[1] = 0x11;
    pdu[2] = 0x02;				/* Disconnect */
    pdu[3] = 0x01;
    SendPdu(pdu, 4);
    Finish();
    CHECK(!working && openFailed && openError == STREAM_NO_DEVICE);
    WAIT(b.nDisc >= 1);
    b.rxLen = 0;
    TimerSleep(30);

    /* the port opens, the attribute misspelled as the JetEye has it */
    OpenPort("Prn1", 1);
    CHECK(!openFailed && unit < 4);
    {
	word u = unit;

	/* reading is not for this port */
	CHECK(Port(DR_STREAM_READ, STREAM_NO_BLOCK, u, 1, data, &r) && r.DR_cx == 0);
	CHECK(Port(DR_STREAM_READ_BYTE, STREAM_NO_BLOCK, u, 0, NULL, NULL));
	/* a unit that is not open */
	CHECK(Port(DR_STREAM_WRITE, STREAM_BLOCK, (u + 1) & 3, 1, data, &r) &&
	      r.DR_ax == STREAM_CLOSED);

	/* 130 bytes: two packets of 60 go out at once, the rest waits */
	b.rxLen = 0;
	CHECK(!Port(DR_STREAM_WRITE, STREAM_BLOCK, u, 130, data, &r) &&
	      r.DR_cx == 130);
	WAIT(b.rxLen >= 124);
	TimerSleep(10);
	{
	    int n = b.rxLen;

	    CHECK(n == 124);
	    CHECK(b.rx[0] == 0x11 && b.rx[1] == lptSrc &&
		  memcmp(b.rx + 2, data, 60) == 0);
	    CHECK(b.rx[62] == 0x11 && b.rx[63] == lptSrc &&
		  memcmp(b.rx + 64, data + 60, 60) == 0);
	}
	b.rxLen = 0;
	/* the writer's space: the stream holds the 10 bytes */
	CHECK(!Port(DR_STREAM_QUERY, STREAM_WRITE, u, 0, NULL, &r));
	CHECK((word) r.DR_ax == 200 - 10);
	/* a byte */
	CHECK(!Port(DR_STREAM_WRITE_BYTE, STREAM_BLOCK, u, 0x5a, NULL, NULL));

	/* close: the rest goes out, then the LSAP is disconnected, and
	 * IRLAP */
	closeHow = (word) STREAM_LINGER;
	closeDone = FALSE;
	Start(CloseWork);
	WAIT(b.rxLen >= 15);
	TimerSleep(10);
	CHECK(b.rxLen >= 15);
	CHECK(b.rx[0] == 0x11 && b.rx[1] == lptSrc &&
	      memcmp(b.rx + 2, data + 120, 10) == 0 && b.rx[12] == 0x5a);
	b.rxLen = 0;
	Finish();
	CHECK(closeDone);
	WAIT(b.nDisc >= 1);
	CHECK(b.nDisc >= 1);
	/* the port is closed again */
	CHECK(Port(DR_STREAM_WRITE, STREAM_BLOCK, u, 1, data, &r) &&
	      r.DR_ax == STREAM_CLOSED);
    }
    TimerSleep(30);

    /* a second open, the peer takes the connection away: the error */
    OpenPort("Prn1", 0);
    CHECK(!openFailed);
    {
	word u = unit;

	b.rxLen = 0;
	/* the peer disconnects the LSAP */
	pdu[0] = (unsigned char) (lptSrc | 0x80);
	pdu[1] = 0x11;
	pdu[2] = 0x02;
	pdu[3] = 0x01;
	SendPdu(pdu, 4);
	TimerSleep(20);
	WAIT(0);
	CHECK(!Port(DR_STREAM_GET_ERROR, 0, u, 0, NULL, &r));
	CHECK((word) r.DR_ax == 0x18);		/* PERROR_FATAL */
	/* discarding the data: no wait for the peer */
	CHECK(!Port(DR_STREAM_WRITE, STREAM_BLOCK, u, 5, data, &r));
	closeHow = STREAM_DISCARD;
	closeDone = FALSE;
	Start(CloseWork);
	Finish();
	CHECK(closeDone);
	/* (the peer ended the LSAP: IrLAP stays up, as IrLMP has it) */
	CHECK(b.nDisc == 0);
	TimerSleep(30);
    }

    /* four ports at the most would be four peers: the slots are free */
    CHECK(Port(DR_STREAM_GET_DEVICE_MAP, 0, 0, 0, NULL, &r) == FALSE);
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
    strcat(top, "IRPORTT");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/SOCKET/irlap.geo", irlap_geode, irlap_geode_size);
    Put("SYSTEM/irlmp.geo", irlmp_geode, irlmp_geode_size);
    Put("SYSTEM/irport.geo", irport_geode, irport_geode_size);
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
    drvp = GeodeUseDriver("irport.geo", IRPORT_PROTO_MAJOR, 0, &e);
    CHECK(drvp != 0);
    if (!drvp) {
	printf("irport.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    irport = DriverStrategyOf(GeodeInfoDriver(drvp));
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
     * with it the IRLAP link) lives as long as one client does; the driver
     * is not the last client when it unregisters its own */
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
    printf("irport: ok\n");
    return 0;
}
