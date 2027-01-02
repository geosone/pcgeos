/*
 * test_irlmpstack.c -- the state machines of the IrLMP library
 * (Library/Irlmp: Isap, IrlapFsm, StationFsm, LsapFsm, Main; Port32/ABI.md
 * 13ih).  The library registers with the IRLAP driver, whose serial line
 * is a pseudo terminal; the peer is a station of the driver on the other
 * end of the pty, driven by the test through the control hook of the
 * driver.  The test is the IrLMP layer of the peer: it reads the LM-PDUs
 * the library sends and writes the ones the other side would, byte by byte
 * as the IrLMP specification has them.  (One instance of the library per
 * process: the peer cannot be a second library.)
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
#include <Internal/socketDr.h>
#include <thread.h>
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
    serial_geode[], netutils_geode[];
extern const unsigned long irlmp_geode_size, irlap_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, stream_geode_size, serial_geode_size,
    netutils_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverStrategy *irlap;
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

/* ---- the library ---- */

typedef struct {
    word size, offset;
    optr data;
} DataArgs;			/* IrlmpDataArgs */
typedef struct {
    byte param[10];		/* IrlapConnectionParams: 9 bytes + align */
    dword addr;
    word flags;
} Qos;				/* QualityOfService */
typedef struct {
    word size, offset;
    optr data;
    dword irlapAddr;
    byte lsapSel, unused;
    Qos qos;
} ConnArgs;			/* IrlmpConnectArgs */

#define IIC_DISCOVER_DEVICES_INDICATION	0
#define IIC_DISCOVER_DEVICES_CONFIRMATION 2
#define IIC_CONNECT_INDICATION		4
#define IIC_CONNECT_CONFIRMATION	6
#define IIC_DISCONNECT_INDICATION	8
#define IIC_STATUS_INDICATION		0xa
#define IIC_STATUS_CONFIRMATION		0xc
#define IIC_DATA_INDICATION		0xe
#define IIC_UDATA_INDICATION		0x10

#define E_REGISTER	38
#define E_UNREGISTER	39
#define E_DISCOVER	40
#define E_CONNECT	41
#define E_RESPONSE	42
#define E_DISCONNECT	43
#define E_STATUS	44
#define E_DATA		45
#define E_UDATA		46
#define E_PACKET	47
#define E_TTPREG	48
#define E_TTPUNREG	49
#define E_TTPCONN	50
#define E_TTPRESP	51
#define E_TTPDATA	52
#define E_TTPFREE	53
#define E_TTPDISC	54
#define E_TTPSTAT	55
#define E_TTPADV	56
#define E_IASREQ	57
#define E_IASDISC	58
#define E_IRDBOPEN	0
#define E_IRDBCLOSE	1
#define E_IRDBCREATE	2
#define E_IRDBADD	4
static void *fn[64];
static void Quiet(void);
static void *nuCreate, *nuAllocLock, *nuFree, *nuLock, *nuUnlock;

typedef void CbProc(word client, word type, word extra, void *data,
		    word status);

static int Register(unsigned char *sel, word extra, CbProc *cb, word *client)
{
    return ((int (*)(unsigned char *, word, CbProc *, word *))
	    fn[E_REGISTER])(sel, extra, cb, client);
}

/* what the callbacks saw */
static struct {
    int nDiscConf, discEntries, discStatus;
    unsigned long discAddr;
    int nConnInd, nConnConf, nDisc, nData, nUData, nStatusConf;
    word connSel, connSize, discReason, extra;
    byte qosSizeOut, qosSizeIn, qosWinIn;
    unsigned long connAddr;
    unsigned char data[300];
    int dataLen;
    unsigned char connData[64];
    int connLen;
    word lastClient;
    int nTtp, nIas, iasCount;
    word lastStatus, iasStatus, iasLen[4];
    unsigned char iasEl[4][64];
} L;
static MemHandle huge;

static void CopyData(const DataArgs *a, unsigned char *to, int max, int *len)
{
    unsigned char *base;

    *len = 0;
    if (!a->size)
	return;
    base = ((unsigned char *(*)(MemHandle)) nuLock)(OptrToHandle(a->data));
    if (a->size <= max) {
	memcpy(to, (unsigned char *) LMemDeref(a->data) + a->offset, a->size);
	*len = a->size;
    }
    (void) base;
    ((void (*)(MemHandle)) nuUnlock)(OptrToHandle(a->data));
    ((unsigned char (*)(optr)) nuFree)(a->data);
}

static void Cb(word client, word type, word extra, void *data, word status)
{
    L.lastClient = client;
    L.extra = extra;
    if (type >= 0x14) {		/* TinyTP kinds: the same events */
	static const word map[] = { IIC_CONNECT_INDICATION,
		IIC_CONNECT_CONFIRMATION, IIC_DISCONNECT_INDICATION,
		IIC_DATA_INDICATION, IIC_STATUS_CONFIRMATION };

	L.nTtp++;
	type = map[(type - 0x14) / 2];
    }
    switch (type) {
    case IIC_DISCOVER_DEVICES_CONFIRMATION: {
	optr arr = *(optr *) data;
	MemHandle mh = OptrToHandle(arr);

	MemLock(mh);
	L.discEntries = ChunkArrayGetCount(arr);
	if (L.discEntries) {
	    unsigned char *e = ChunkArrayElementToPtr(arr, 0, NULL);

	    memcpy(&L.discAddr, e + 4, 4);	/* DL_devAddr after the word and the padding */
	}
	MemUnlock(mh);
	L.discStatus = status;
	L.nDiscConf++;
	break;
    }
    case IIC_CONNECT_INDICATION:
    case IIC_CONNECT_CONFIRMATION: {
	ConnArgs *a = data;
	DataArgs d;

	L.connSel = a->lsapSel;
	L.connAddr = a->irlapAddr;
	L.qosSizeOut = a->qos.param[2];	/* ICP_dataSize */
	L.qosSizeIn = a->qos.param[7];	/* ICP_dataSizeIn */
	L.qosWinIn = a->qos.param[8];	/* ICP_windowSizeIn */
	d.size = a->size;
	d.offset = a->offset;
	d.data = a->data;
	CopyData(&d, L.connData, sizeof(L.connData), &L.connLen);
	L.connSize = (word) L.connLen;
	if (type == IIC_CONNECT_INDICATION)
	    L.nConnInd++;
	else
	    L.nConnConf++;
	break;
    }
    case IIC_DISCONNECT_INDICATION:
	L.discReason = status;
	CopyData(data, L.data, sizeof(L.data), &L.dataLen);
	L.nDisc++;
	break;
    case IIC_DATA_INDICATION:
    case IIC_UDATA_INDICATION:
	CopyData(data, L.data, sizeof(L.data), &L.dataLen);
	if (type == IIC_DATA_INDICATION)
	    L.nData++;
	else
	    L.nUData++;
	break;
    case 0x12: {			/* IIC_GET_VALUE_BY_CLASS_CONFIRMATION */
	L.nIas++;
	L.iasStatus = status;
	if (status == 0 && data) {
	    optr arr = *(optr *) data;
	    MemHandle mh = OptrToHandle(arr);
	    int i;

	    MemLock(mh);
	    L.iasCount = ChunkArrayGetCount(arr);
	    for (i = 0; i < L.iasCount && i < 4; i++) {
		word sz = 0;
		unsigned char *e = ChunkArrayElementToPtr(arr, i, &sz);

		L.iasLen[i] = sz;
		memcpy(L.iasEl[i], e, sz < 64 ? sz : 64);
	    }
	    MemUnlock(mh);
	}
	break;
    }
    case IIC_STATUS_CONFIRMATION:
	L.lastStatus = status;
	L.nStatusConf++;
	break;
    default:
	break;
    }
}

/* a HugeLMem buffer with the data at the offset */
static optr NewBuf(const void *data, int n, word offset)
{
    optr buf = 0;

    ((unsigned char (*)(MemHandle, unsigned short, unsigned short, optr *))
     nuAllocLock)(huge, (word) (offset + n), 0xffff, &buf);
    if (buf) {
	memset(LMemDeref(buf), 0, offset + n);
	memcpy((unsigned char *) LMemDeref(buf) + offset, data, n);
	((void (*)(MemHandle)) nuUnlock)(OptrToHandle(buf));
    }
    return buf;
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

static void ScenarioTtp(void);
static void ScenarioIasServer(void);
static void ScenarioIasClient(void);

static void Scenario(void)
{
    unsigned char sel = 0x05, sel2 = 0xff, selDisc = 0x80;
    word client, client2, clientDisc;
    ConnArgs ca;
    DataArgs da;
    IrlapQos q;
    int r;
    static const unsigned char pay[20] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
					   12, 13, 14, 15, 16, 17, 18, 19, 20 };
    unsigned char pdu[64];

    r = Register(&sel, 7, Cb, &client);
    CHECK(r == 0 && sel == 5 && client != 0);
    if (r) {
	return;
    }
    {
	/* the serial driver set the line: raw again (the frames have any byte) */
	struct termios t2;

	tcgetattr(ptySlave, &t2);
	cfmakeraw(&t2);
	tcsetattr(ptySlave, TCSANOW, &t2);
    }
    CHECK(Register(&sel2, 8, Cb, &client2) == 0 && sel2 != 0xff && sel2 != 5);
    CHECK(Register(&selDisc, 9, Cb, &clientDisc) == 0 && selDisc == 0x80);

    /* discovery: the peer answers, the cache has it */
    ((int (*)(word, word)) fn[E_DISCOVER])(clientDisc, 0);
    WAIT(L.nDiscConf >= 1);
    CHECK(L.nDiscConf == 1 && L.discEntries == 1 && L.discStatus == 0);
    CHECK(L.discAddr == 0x22222222UL && L.extra == 9);

    /* connect to the peer's LSAP 9: IrLAP first, then the Connect PDU */
    memset(&ca, 0, sizeof(ca));
    ca.irlapAddr = 0x22222222UL;
    ca.lsapSel = 9;
    ca.qos.flags = QOSF_DEFAULT_PARAMS;
    CHECK(((int (*)(word, ConnArgs *)) fn[E_CONNECT])(client, &ca) == 0);
    CHECK(((int (*)(word, ConnArgs *)) fn[E_CONNECT])(client, &ca) == 0xa);	/* IE_ALREADY_CONNECTED */
    WAIT(b.nConnInd >= 1);
    CHECK(b.nConnInd == 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.rxLen >= 4);
    {
	static const unsigned char want[4] = { 0x89, 0x05, 0x01, 0x00 };

	CHECK(RxIs(want, 4));
    }
    b.rxLen = 0;
    {
	static const unsigned char cc[4] = { 0x85, 0x09, 0x81, 0x00 };

	SendPdu(cc, 4);
    }
    WAIT(L.nConnConf >= 1);
    CHECK(L.nConnConf == 1 && L.connSel == 9 && L.connAddr == 0x22222222UL);
    CHECK(L.extra == 7 && L.connSize == 0);
    /* the negotiated parameters reach the client with both directions
     * (the asm's IrlapConnectionParams has ICP_dataSizeIn and
     * ICP_windowSizeIn; the C struct had neither): 64 bytes and one frame
     * each way with the default parameters of both stations */
    CHECK(L.qosSizeOut == 0x01 && L.qosSizeIn == 0x01 && L.qosWinIn == 0x01);

    /* data both ways */
    da.size = 20;
    da.offset = 4;
    da.data = NewBuf(pay, 20, 4);
    CHECK(((int (*)(word, DataArgs *)) fn[E_DATA])(client, &da) == 0);
    WAIT(b.rxLen >= 22);
    CHECK(b.rxLen == 22 && b.rx[0] == 0x09 && b.rx[1] == 0x05 &&
	  memcmp(b.rx + 2, pay, 20) == 0);
    b.rxLen = 0;
    pdu[0] = 0x05;
    pdu[1] = 0x09;
    memcpy(pdu + 2, pay, 15);
    SendPdu(pdu, 17);
    WAIT(L.nData >= 1);
    CHECK(L.nData == 1 && L.dataLen == 15 && memcmp(L.data, pay, 15) == 0);
    /* expedited data to the peer */
    da.size = 6;
    da.offset = 4;
    da.data = NewBuf(pay, 6, 4);
    CHECK(((int (*)(word, DataArgs *)) fn[E_UDATA])(client, &da) == 0);
    WAIT(b.rxLen >= 8);
    CHECK(b.rxLen == 8 && b.rx[0] == 0x09 && b.rx[1] == 0x05 &&
	  memcmp(b.rx + 2, pay, 6) == 0);
    b.rxLen = 0;
    /* the status */
    CHECK(((int (*)(word)) fn[E_STATUS])(client) == 0);
    WAIT(L.nStatusConf >= 1);
    CHECK(L.nStatusConf == 1);
    /* the library's side of a data request on an LSAP not connected */
    da.size = 4;
    da.offset = 4;
    da.data = NewBuf(pay, 4, 4);
    CHECK(((int (*)(word, DataArgs *)) fn[E_DATA])(client2, &da) == 6);	/* IE_LSAP_DISCONNECTED */
    ((unsigned char (*)(optr)) nuFree)(da.data);

    /* disconnect: the Disconnect PDU, then IrLAP */
    da.size = 0;
    CHECK(((int (*)(word, DataArgs *, word)) fn[E_DISCONNECT])(client, &da, 1) == 0);
    WAIT(b.nDisc >= 1);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x89 && b.rx[1] == 0x05 &&
	  b.rx[2] == 0x02 && b.rx[3] == 0x01);
    CHECK(b.nDisc == 1);
    CHECK(((int (*)(word, DataArgs *, word)) fn[E_DISCONNECT])(client, &da, 1) == 6);
    b.rxLen = 0;

    /* the line is quiet for a while before the peer connects (media busy) */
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
    /* the peer connects: IrLAP is answered by the library itself */
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = b.libDev;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    b.nConnConf = 0;
    StationPost(sb, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.nConnConf >= 1);
    CHECK(b.nConnConf == 1);
    /* a Connect PDU for our LSAP 5 with two bytes of user data */
    pdu[0] = 0x85; pdu[1] = 0x0b; pdu[2] = 0x01; pdu[3] = 0x00;
    pdu[4] = 'h'; pdu[5] = 'i';
    SendPdu(pdu, 6);
    WAIT(L.nConnInd >= 1);
    CHECK(L.nConnInd == 1 && L.connSel == 0x0b && L.connSize == 2 &&
	  memcmp(L.connData, "hi", 2) == 0 && L.extra == 7);
    da.size = 0;
    CHECK(((int (*)(word, DataArgs *)) fn[E_RESPONSE])(client, &da) == 0);
    WAIT(b.rxLen >= 4);
    {
	static const unsigned char want[4] = { 0x8b, 0x05, 0x81, 0x00 };

	CHECK(RxIs(want, 4));
    }
    b.rxLen = 0;
    CHECK(((int (*)(word, DataArgs *)) fn[E_RESPONSE])(client, &da) == 0xe);
    /* a Connect PDU for an LSAP nobody has: the Disconnect PDU of the library */
    pdu[0] = 0xb3; pdu[1] = 0x0b; pdu[2] = 0x01; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    WAIT(b.rxLen >= 4);
    {
	static const unsigned char want[4] = { 0x8b, 0x33, 0x02, 0x06 };

	CHECK(RxIs(want, 4));
    }
    b.rxLen = 0;
    /* the peer disconnects the LSAP */
    pdu[0] = 0x85; pdu[1] = 0x0b; pdu[2] = 0x02; pdu[3] = 0x01; pdu[4] = 'x';
    SendPdu(pdu, 5);
    WAIT(L.nDisc >= 1 + 0 && L.nDisc >= 1);
    CHECK(L.nDisc == 1 && L.discReason == 1 && L.dataLen == 1 && L.data[0] == 'x');
    /* the peer ends IrLAP */
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, NULL, 0);
    WAIT(b.nDisc >= 2);
    TimerSleep(30);


    /* the library ends a link the peer made as primary: the library is the
     * secondary and IrLMP asks IrLAP to disconnect with the last LSAP
     * (force); a secondary cannot send a DISC, it asks the primary
     * (RD, then the primary's DISC; the asm's DisconnectRequestXMIT_S) */
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = b.libDev;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    b.nConnConf = 0;
    b.nDisc = 0;
    StationPost(sb, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.nConnConf >= 1);
    CHECK(b.nConnConf == 1 && sb->IS_state != IMS_NDM);
    pdu[0] = 0x85; pdu[1] = 0x0b; pdu[2] = 0x01; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    WAIT(L.nConnInd >= 2);
    CHECK(L.nConnInd == 2);
    b.rxLen = 0;
    da.size = 0;
    CHECK(((int (*)(word, DataArgs *)) fn[E_RESPONSE])(client, &da) == 0);
    WAIT(b.rxLen >= 4);
    b.rxLen = 0;
    CHECK(((int (*)(word, DataArgs *, word)) fn[E_DISCONNECT])(client, &da, 1) == 0);
    WAIT(b.rxLen >= 4 && b.nDisc >= 1);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x8b && b.rx[1] == 0x05 &&
	  b.rx[2] == 0x02);
    CHECK(b.nDisc == 1);
    TimerSleep(30);
    CHECK(sb->IS_state == IMS_NDM);
    ScenarioIasServer();
    ScenarioTtp();
    ScenarioIasClient();

    ((void (*)(word)) fn[E_UNREGISTER])(client);
    ((void (*)(word)) fn[E_UNREGISTER])(client2);
    ((void (*)(word)) fn[E_UNREGISTER])(clientDisc);
}

/* ---- TinyTP: credit, the transmit queue, the PDU header ---- */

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

static int TtpData(word tc, const unsigned char *d, int n)
{
    DataArgs da;
    int r;

    da.size = n;
    da.offset = 5;			/* TTP_HEADER_SIZE */
    da.data = NewBuf(d, n, 5);
    r = ((int (*)(word, DataArgs *)) fn[E_TTPDATA])(tc, &da);
    if (r)
	((unsigned char (*)(optr)) nuFree)(da.data);
    return r;
}

static word TtpFree(word tc)
{
    return ((word (*)(word)) fn[E_TTPFREE])(tc);
}

static void ScenarioTtp(void)
{
    unsigned char sel = 0x06, seq[64], pdu[64], want[64];
    word tc;
    ConnArgs ca;
    DataArgs da;
    IrlapQos q;
    int i, n, r;

    for (i = 0; i < 64; i++)
	seq[i] = (unsigned char) (0x40 + i);
    Quiet();
    CHECK(((int (*)(unsigned char *, word, CbProc *, word *)) fn[E_TTPREG])(&sel, 11, Cb, &tc) == 0);
    CHECK(sel == 6 && tc != 0);

    /* connect out: IrLAP, then the Connect PDU with the TTP byte (credit 0) */
    memset(&L, 0, sizeof(L));
    b.rxLen = 0;
    b.nConnInd = 0;
    b.nDisc = 0;
    memset(&ca, 0, sizeof(ca));
    ca.irlapAddr = 0x22222222UL;
    ca.lsapSel = 9;
    ca.qos.flags = QOSF_DEFAULT_PARAMS;
    CHECK(((int (*)(word, ConnArgs *)) fn[E_TTPCONN])(tc, &ca) == 0);
    WAIT(b.nConnInd >= 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.rxLen >= 5);
    {
	static const unsigned char w[5] = { 0x89, 0x06, 0x01, 0x00, 0x00 };

	CHECK(RxIs(w, 5));
    }
    b.rxLen = 0;
    {
	static const unsigned char cc[5] = { 0x86, 0x09, 0x81, 0x00, 0x03 };

	SendPdu(cc, 5);			/* we give 3 credits */
    }
    WAIT(L.nConnConf >= 1);
    CHECK(L.nConnConf == 1 && L.connSel == 9 && L.connSize == 0 &&
	  L.nTtp == 1 && L.extra == 11);
    CHECK(TtpFree(tc) == 7);		/* 3 credits + 4 queue entries */

    /* 7 data requests: three go out, four are queued, the eighth is full */
    for (i = 0; i < 7; i++)
	CHECK(TtpData(tc, seq + 4 * i, 4) == 0);
    CHECK(TtpData(tc, seq, 4) == 0x18);	/* IE_TTP_TX_QUEUE_FULL */
    CHECK(TtpFree(tc) == 0);
    WAIT(b.rxLen >= 21);
    TimerSleep(10);
    CHECK(b.rxLen == 21);
    for (i = 0; i < 3 && b.rxLen == 21; i++) {
	want[0] = 0x09; want[1] = 0x06; want[2] = 0;
	memcpy(want + 3, seq + 4 * i, 4);
	CHECK(memcmp(b.rx + 7 * i, want, 7) == 0);
    }
    /* the status: data waits in the queue (CS_UNACKED_DATA) */
    CHECK(((int (*)(word)) fn[E_TTPSTAT])(tc) == 0);
    WAIT(L.nStatusConf >= 1);
    CHECK(L.nStatusConf == 1 && (L.lastStatus & 0x4000) != 0);
    /* the peer's credit-only PDU (2): two queued requests go out */
    b.rxLen = 0;
    pdu[0] = 0x06; pdu[1] = 0x09; pdu[2] = 0x02;
    SendPdu(pdu, 3);
    WAIT(b.rxLen >= 14);
    TimerSleep(10);
    CHECK(b.rxLen == 14);
    for (i = 0; i < 2 && b.rxLen == 14; i++) {
	want[0] = 0x09; want[1] = 0x06; want[2] = 0;
	memcpy(want + 3, seq + 4 * (3 + i), 4);
	CHECK(memcmp(b.rx + 7 * i, want, 7) == 0);
    }
    CHECK(TtpFree(tc) == 2);
    b.rxLen = 0;
    pdu[2] = 0x05;			/* credit 5 with the M bit: ignored */
    pdu[2] |= 0x80;
    SendPdu(pdu, 3);
    WAIT(b.rxLen >= 14);
    TimerSleep(10);
    CHECK(b.rxLen == 14);
    for (i = 0; i < 2 && b.rxLen == 14; i++) {
	want[0] = 0x09; want[1] = 0x06; want[2] = 0;
	memcpy(want + 3, seq + 4 * (5 + i), 4);
	CHECK(memcmp(b.rx + 7 * i, want, 7) == 0);
    }
    CHECK(TtpFree(tc) == 4 + 3);	/* 5 - 2 credits left */

    /* credit for the peer: one PDU without data, at most 127 at a time */
    b.rxLen = 0;
    ((void (*)(word, word)) fn[E_TTPADV])(tc, 200);
    WAIT(b.rxLen >= 3);
    {
	static const unsigned char w[3] = { 0x09, 0x06, 0x7f };

	CHECK(RxIs(w, 3));
    }
    b.rxLen = 0;
    CHECK(TtpData(tc, seq, 4) == 0);	/* the rest (73) goes with data */
    WAIT(b.rxLen >= 7);
    CHECK(b.rxLen == 7 && b.rx[2] == 73 && memcmp(b.rx + 3, seq, 4) == 0);
    b.rxLen = 0;
    /* data from the peer: a credit-only PDU is not a data indication */
    pdu[0] = 0x06; pdu[1] = 0x09; pdu[2] = 0x01;
    SendPdu(pdu, 3);
    pdu[2] = 0x80; pdu[3] = 'a'; pdu[4] = 'b';		/* M bit set */
    SendPdu(pdu, 5);
    WAIT(L.nData >= 1);
    TimerSleep(10);
    CHECK(L.nData == 1 && L.dataLen == 2 && memcmp(L.data, "ab", 2) == 0);
    CHECK(TtpFree(tc) == 4 + 3);	/* credit: 3 - 1 + 1 */

    /* the disconnect waits behind the data in the queue */
    n = TtpFree(tc) - 4;		/* send credits */
    for (i = 0; i < n; i++)
	CHECK(TtpData(tc, seq + i, 1) == 0);
    WAIT(b.rxLen >= 4 * n);
    TimerSleep(10);
    CHECK(b.rxLen == 4 * n);
    b.rxLen = 0;
    CHECK(TtpData(tc, seq + 20, 2) == 0);	/* queued: no credit */
    da.size = 0;
    da.offset = 0;
    da.data = 0;
    CHECK(((int (*)(word, DataArgs *)) fn[E_TTPDISC])(tc, &da) == 0);
    TimerSleep(10);
    CHECK(b.rxLen == 0 && b.nDisc == 0);
    pdu[0] = 0x06; pdu[1] = 0x09; pdu[2] = 0x03;
    SendPdu(pdu, 3);
    WAIT(b.nDisc >= 1);
    CHECK(b.rxLen == 5 + 4 && b.rx[0] == 0x09 && b.rx[1] == 0x06 &&
	  b.rx[3] == 0x54 && b.rx[4] == 0x55);
    CHECK(b.rx[5] == 0x89 && b.rx[6] == 0x06 && b.rx[7] == 0x02 &&
	  b.rx[8] == 0x01);
    CHECK(L.nDisc == 0);
    CHECK(((int (*)(word, DataArgs *)) fn[E_TTPDATA])(tc, &da) == 6);

    /* the peer connects: its Connect PDU has the credit in the TTP byte */
    Quiet();
    memset(&L, 0, sizeof(L));
    b.rxLen = 0;
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = b.libDev;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    b.nConnConf = 0;
    StationPost(sb, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.nConnConf >= 1);
    pdu[0] = 0x86; pdu[1] = 0x0b; pdu[2] = 0x01; pdu[3] = 0x00;
    pdu[4] = 0x05; pdu[5] = 'h'; pdu[6] = 'i';
    SendPdu(pdu, 7);
    WAIT(L.nConnInd >= 1);
    CHECK(L.nConnInd == 1 && L.connSel == 0x0b && L.connSize == 2 &&
	  memcmp(L.connData, "hi", 2) == 0 && L.nTtp == 1 && L.extra == 11);
    CHECK(TtpFree(tc) == 4 + 5);
    da.size = 0;
    CHECK(((int (*)(word, DataArgs *)) fn[E_TTPRESP])(tc, &da) == 0);
    WAIT(b.rxLen >= 5);
    {
	static const unsigned char w[5] = { 0x8b, 0x06, 0x81, 0x00, 0x00 };

	CHECK(RxIs(w, 5));
    }
    b.rxLen = 0;
    pdu[0] = 0x86; pdu[1] = 0x0b; pdu[2] = 0x02; pdu[3] = 0x01;
    SendPdu(pdu, 4);
    WAIT(L.nDisc >= 1);
    CHECK(L.nDisc == 1 && L.discReason == 1 && L.nTtp == 2);
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, NULL, 0);
    WAIT(b.nDisc >= 2);
    TimerSleep(30);
    r = ((int (*)(word)) fn[E_TTPUNREG])(tc);
    CHECK(r == 0);
}

/* ---- IAS: the library as the server and as the client ---- */

typedef struct {
    unsigned long irlapAddr;
    const unsigned char *className, *attributeName;
} GvbcArgs;			/* IrlmpGetValueByClassRequestArgs */

static word IrdbCreate(const char *cls, word *id)
{
    return ((word (*)(const char *, word, word, word, word *))
	    fn[E_IRDBCREATE])(cls, 0, 0x55, 0, id);
}

static word IrdbAdd(word id, const char *name, word type, const void *data,
		    word len)
{
    word count;

    return ((word (*)(word, const char *, word, word, const void *, word,
		      word *)) fn[E_IRDBADD])(id, name, 0, type, data, len,
					      &count);
}

/* the IAS server: the peer is a client of it */
static void ScenarioIasServer(void)
{
    unsigned char pdu[200], want[200];
    word id1, id2;
    unsigned long five = 0x01020304UL;
    IrlapQos q;
    int n, i;


    Quiet();
    memset(&L, 0, sizeof(L));
    b.rxLen = 0;
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = b.libDev;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    b.nConnConf = 0;
    StationPost(sb, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.nConnConf >= 1);
    CHECK(b.nConnConf >= 1);
    CHECK(((word (*)(void)) fn[E_IRDBOPEN])() == 0);
    CHECK(IrdbCreate("Device", &id1) == 0);
    CHECK(IrdbAdd(id1, "DeviceName", 3, "ab", 2) == 0);	/* a user string, ASCII */
    CHECK(IrdbCreate("Device", &id2) == 0);
    CHECK(IrdbAdd(id2, "DeviceName", 1, &five, 0) == 0);	/* an integer */
    CHECK(IrdbAdd(id2, "Blob", 2, "\x09\x08\x07", 3) == 0);	/* an octet sequence */
    /* the Connect PDU to the IAS LSAP 0: the library makes a server for it */
    pdu[0] = 0x80; pdu[1] = 0x0c; pdu[2] = 0x01; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    WAIT(b.rxLen >= 4);
    {
	static const unsigned char w[4] = { 0x8c, 0x00, 0x81, 0x00 };

	CHECK(RxIs(w, 4));
    }
    b.rxLen = 0;
    /* GetValueByClass "Device" "DeviceName": two objects */
    pdu[0] = 0x00; pdu[1] = 0x0c; pdu[2] = 0x84;
    pdu[3] = 6; memcpy(pdu + 4, "Device", 6);
    pdu[10] = 10; memcpy(pdu + 11, "DeviceName", 10);
    SendPdu(pdu, 21);
    n = 0;
    want[n++] = 0x0c; want[n++] = 0x00; want[n++] = 0x84; want[n++] = 0;
    want[n++] = 0; want[n++] = 2;
    want[n++] = (unsigned char) (id1 >> 8); want[n++] = (unsigned char) id1;
    want[n++] = 3; want[n++] = 0; want[n++] = 2; want[n++] = 'a'; want[n++] = 'b';
    want[n++] = (unsigned char) (id2 >> 8); want[n++] = (unsigned char) id2;
    want[n++] = 1; want[n++] = 1; want[n++] = 2; want[n++] = 3; want[n++] = 4;
    WAIT(b.rxLen >= n);
    TimerSleep(10);
    CHECK(RxIs(want, n));
    b.rxLen = 0;
    /* an octet sequence */
    pdu[3] = 6; pdu[10] = 4; memcpy(pdu + 11, "Blob", 4);
    SendPdu(pdu, 15);
    n = 0;
    want[n++] = 0x0c; want[n++] = 0x00; want[n++] = 0x84; want[n++] = 0;
    want[n++] = 0; want[n++] = 1;
    want[n++] = (unsigned char) (id2 >> 8); want[n++] = (unsigned char) id2;
    want[n++] = 2; want[n++] = 0; want[n++] = 3; want[n++] = 9; want[n++] = 8;
    want[n++] = 7;
    WAIT(b.rxLen >= n);
    TimerSleep(10);
    CHECK(RxIs(want, n));
    b.rxLen = 0;
    /* no such attribute, no such class */
    pdu[10] = 3; memcpy(pdu + 11, "Zzz", 3);
    SendPdu(pdu, 14);
    {
	static const unsigned char w[6] = { 0x0c, 0x00, 0x84, 0x02, 0, 0 };

	WAIT(b.rxLen >= 6);
	CHECK(RxIs(w, 6));
    }
    b.rxLen = 0;
    pdu[3] = 4; memcpy(pdu + 4, "Nope", 4); pdu[8] = 3; memcpy(pdu + 9, "Zzz", 3);
    SendPdu(pdu, 12);
    {
	static const unsigned char w[6] = { 0x0c, 0x00, 0x84, 0x01, 0, 0 };

	WAIT(b.rxLen >= 6);
	CHECK(RxIs(w, 6));
    }
    b.rxLen = 0;
    /* an op code the server does not know: the error return code */
    pdu[2] = 0x81;
    SendPdu(pdu, 12);
    {
	static const unsigned char w[4] = { 0x0c, 0x00, 0x81, 0xff };

	WAIT(b.rxLen >= 4);
	CHECK(RxIs(w, 4));
    }
    b.rxLen = 0;
    /* a request in two frames: the first is acknowledged, the second is
     * executed (two names of 60 bytes) */
    pdu[0] = 0x00; pdu[1] = 0x0c; pdu[2] = 0x04;
    pdu[3] = 60; memset(pdu + 4, 'X', 60);
    pdu[64] = 60; memset(pdu + 65, 'Y', 60);
    SendPdu(pdu, 3 + 40);		/* the first 40 bytes of the arguments */
    {
	static const unsigned char w[3] = { 0x0c, 0x00, 0x44 };

	WAIT(b.rxLen >= 3);
	CHECK(RxIs(w, 3));
    }
    b.rxLen = 0;
    {
	unsigned char f2[200];

	f2[0] = 0x00; f2[1] = 0x0c; f2[2] = 0x04;
	memcpy(f2 + 3, pdu + 3 + 40, 40);
	SendPdu(f2, 3 + 40);		/* the second, acknowledged too */
	WAIT(b.rxLen >= 3);
	CHECK(b.rxLen == 3 && b.rx[2] == 0x44);
	b.rxLen = 0;
	f2[2] = 0x84;
	memcpy(f2 + 3, pdu + 3 + 80, 42);
	SendPdu(f2, 3 + 42);
    }
    {
	static const unsigned char w[6] = { 0x0c, 0x00, 0x84, 0x01, 0, 0 };

	WAIT(b.rxLen >= 6);
	CHECK(RxIs(w, 6));
    }
    b.rxLen = 0;
    /* an acknowledgement frame with no request is not one */
    pdu[0] = 0x00; pdu[1] = 0x0c; pdu[2] = 0x44;
    SendPdu(pdu, 3);
    TimerSleep(10);
    CHECK(b.rxLen == 0);
    /* a second server for a second connection is not needed: the peer
     * disconnects the LSAP and then IrLAP */
    pdu[0] = 0x80; pdu[1] = 0x0c; pdu[2] = 0x02; pdu[3] = 0x01;
    SendPdu(pdu, 4);
    TimerSleep(20);
    CHECK(b.rxLen == 0);
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, NULL, 0);
    WAIT(b.nDisc >= 3);
    TimerSleep(30);
    (void) i;
}

/* the IAS client: the peer is the server */
static void ScenarioIasClient(void)
{
    unsigned char sel = 0xff, pdu[200], src, want[200];
    word client;
    IrlapQos q;
    GvbcArgs a;
    int r, n, l1, total;
    unsigned char cn[62], an[62];

    Quiet();
    memset(&L, 0, sizeof(L));
    b.rxLen = 0;
    b.nConnInd = 0;
    b.nDisc = 0;
    CHECK(Register(&sel, 21, Cb, &client) == 0);
    a.irlapAddr = 0x22222222UL;
    a.className = (const unsigned char *) "\x04" "Test";
    a.attributeName = (const unsigned char *) "\x04" "Attr";
    r = ((int (*)(word, GvbcArgs *)) fn[E_IASREQ])(client, &a);
    CHECK(r == 0);
    WAIT(b.nConnInd >= 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.rxLen >= 4);
    CHECK(b.rxLen == 4 && b.rx[0] == 0x80 && b.rx[2] == 0x01 && b.rx[3] == 0x00);
    src = b.rx[1];
    b.rxLen = 0;
    pdu[0] = (unsigned char) (src | 0x80); pdu[1] = 0x00; pdu[2] = 0x81; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    n = 0;
    want[n++] = 0x00; want[n++] = src; want[n++] = 0x84;
    want[n++] = 4; memcpy(want + n, "Test", 4); n += 4;
    want[n++] = 4; memcpy(want + n, "Attr", 4); n += 4;
    WAIT(b.rxLen >= n);
    TimerSleep(10);
    CHECK(RxIs(want, n));
    b.rxLen = 0;
    /* the answer: an integer and a string */
    n = 0;
    pdu[n++] = src; pdu[n++] = 0x00; pdu[n++] = 0x84; pdu[n++] = 0;
    pdu[n++] = 0; pdu[n++] = 2;
    pdu[n++] = 0; pdu[n++] = 7; pdu[n++] = 1; pdu[n++] = 0; pdu[n++] = 0;
    pdu[n++] = 0; pdu[n++] = 5;
    pdu[n++] = 0; pdu[n++] = 8; pdu[n++] = 3; pdu[n++] = 0; pdu[n++] = 3;
    pdu[n++] = 'a'; pdu[n++] = 'b'; pdu[n++] = 'c';
    SendPdu(pdu, n);
    WAIT(L.nIas >= 1);
    CHECK(L.nIas == 1 && L.iasStatus == 0 && L.iasCount == 2 && L.extra == 21);
    CHECK(L.iasLen[0] == 7 && L.iasEl[0][0] == 7 && L.iasEl[0][1] == 0 &&
	  L.iasEl[0][2] == 1 && L.iasEl[0][3] == 5 && L.iasEl[0][4] == 0);
    CHECK(L.iasLen[1] == 8 && L.iasEl[1][0] == 8 && L.iasEl[1][2] == 3 &&
	  L.iasEl[1][3] == 0 && L.iasEl[1][4] == 3 &&
	  memcmp(L.iasEl[1] + 5, "abc", 3) == 0);
    /* another address while this connection is in use */
    a.irlapAddr = 0x33333333UL;
    CHECK(((int (*)(word, GvbcArgs *)) fn[E_IASREQ])(client, &a) == 0x12);
    a.irlapAddr = 0x22222222UL;
    /* a second request on the connection: the answer in two frames, the
     * first acknowledged */
    memset(&L.nIas, 0, sizeof(int));
    b.rxLen = 0;
    CHECK(((int (*)(word, GvbcArgs *)) fn[E_IASREQ])(client, &a) == 0);
    WAIT(b.rxLen >= 13);
    CHECK(b.rxLen == 13 && b.rx[0] == 0x00 && b.rx[1] == src && b.rx[2] == 0x84);
    b.rxLen = 0;
    n = 0;
    pdu[n++] = src; pdu[n++] = 0x00; pdu[n++] = 0x04; pdu[n++] = 0;
    pdu[n++] = 0; pdu[n++] = 1; pdu[n++] = 0; pdu[n++] = 9; pdu[n++] = 2;
    pdu[n++] = 0; pdu[n++] = 3;
    SendPdu(pdu, n);
    {
	static const unsigned char w[3] = { 0x00, 0x00, 0x44 };

	WAIT(b.rxLen >= 3);
	CHECK(b.rxLen == 3 && b.rx[0] == 0x00 && b.rx[1] == src && b.rx[2] == 0x44);
	(void) w;
    }
    b.rxLen = 0;
    CHECK(L.nIas == 0);
    pdu[0] = src; pdu[1] = 0x00; pdu[2] = 0x84; pdu[3] = 1; pdu[4] = 2; pdu[5] = 3;
    SendPdu(pdu, 6);
    WAIT(L.nIas >= 1);
    CHECK(L.nIas == 1 && L.iasStatus == 0 && L.iasCount == 1 && L.iasLen[0] == 8 &&
	  L.iasEl[0][0] == 9 && L.iasEl[0][2] == 2 && L.iasEl[0][3] == 3 &&
	  L.iasEl[0][4] == 0 && L.iasEl[0][5] == 1 && L.iasEl[0][7] == 3);
    /* a request of two long names: two frames, each but the last acknowledged */
    L.nIas = 0;
    memset(cn, 'C', sizeof(cn));
    memset(an, 'A', sizeof(an));
    cn[0] = 60;
    an[0] = 60;
    a.className = cn;
    a.attributeName = an;
    CHECK(((int (*)(word, GvbcArgs *)) fn[E_IASREQ])(client, &a) == 0);
    WAIT(b.rxLen >= 8);
    TimerSleep(10);
    l1 = b.rxLen;
    CHECK(l1 > 8 && l1 < 125 && b.rx[0] == 0x00 && b.rx[1] == src &&
	  (b.rx[2] & 0x80) == 0 && (b.rx[2] & 0x3f) == 4);
    pdu[0] = src; pdu[1] = 0x00; pdu[2] = 0x44;
    SendPdu(pdu, 3);
    WAIT(b.rxLen > l1);
    TimerSleep(10);
    total = b.rxLen;
    CHECK(total > l1 && b.rx[l1 + 2] == 0x84);
    CHECK(total - 6 == 122 && memcmp(b.rx + 3, cn, 61) == 0);
    CHECK(l1 - 3 + total - l1 - 3 == 122);
    {
	unsigned char all[130];

	memcpy(all, b.rx + 3, l1 - 3);
	memcpy(all + l1 - 3, b.rx + l1 + 3, total - l1 - 3);
	CHECK(memcmp(all, cn, 61) == 0 && memcmp(all + 61, an, 61) == 0);
    }
    b.rxLen = 0;
    pdu[0] = src; pdu[1] = 0x00; pdu[2] = 0x84; pdu[3] = 1;	/* no such class */
    SendPdu(pdu, 4);
    WAIT(L.nIas >= 1);
    CHECK(L.nIas == 1 && L.iasStatus == 1);
    /* the client has no more use of the IAS connection: the Disconnect PDU
     * and IrLAP */
    L.nIas = 0;
    CHECK(((int (*)(word)) fn[E_IASDISC])(client) == 0);
    WAIT(b.nDisc >= 1);
    {
	unsigned char w[4];

	w[0] = 0x80; w[1] = src; w[2] = 0x02; w[3] = 0x01;	/* IDR_USER_REQUEST: what the LSAP FSM sends */
	CHECK(RxIs(w, 4));
    }
    b.rxLen = 0;
    TimerSleep(30);
    /* the peer takes the connection away while a request is outstanding */
    Quiet();
    a.className = (const unsigned char *) "\x04" "Test";
    a.attributeName = (const unsigned char *) "\x04" "Attr";
    b.nConnInd = 0;
    b.nDisc = 0;
    CHECK(((int (*)(word, GvbcArgs *)) fn[E_IASREQ])(client, &a) == 0);
    WAIT(b.nConnInd >= 1);
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    WAIT(b.rxLen >= 4);
    src = b.rx[1];
    b.rxLen = 0;
    pdu[0] = (unsigned char) (src | 0x80); pdu[1] = 0x00; pdu[2] = 0x81; pdu[3] = 0x00;
    SendPdu(pdu, 4);
    WAIT(b.rxLen >= 13);
    b.rxLen = 0;
    pdu[0] = (unsigned char) (src | 0x80); pdu[1] = 0x00; pdu[2] = 0x02; pdu[3] = 0x01;
    SendPdu(pdu, 4);
    WAIT(L.nIas >= 1);
    CHECK(L.nIas == 1 && L.iasStatus == 0xff);
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, NULL, 0);
    WAIT(b.nDisc >= 1);
    TimerSleep(30);
    ((void (*)(word)) fn[E_UNREGISTER])(client);
    CHECK(((word (*)(void)) fn[E_IRDBCLOSE])() == 0);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv, ansic, lib, nu;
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
    strcat(top, "IRLMPSTK");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/SOCKET/irlap.geo", irlap_geode, irlap_geode_size);
    Put("SYSTEM/irlmp.geo", irlmp_geode, irlmp_geode_size);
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
    nu = GeodeUseLibrary("netutils.geo", 0, 0, &e);
    CHECK(nu != 0);
    nuCreate = ProcGetLibraryEntry(nu, 1);
    nuAllocLock = ProcGetLibraryEntry(nu, 4);
    nuFree = ProcGetLibraryEntry(nu, 5);
    nuLock = ProcGetLibraryEntry(nu, 6);
    nuUnlock = ProcGetLibraryEntry(nu, 7);
    huge = ((MemHandle (*)(unsigned short, unsigned short, unsigned short))
	    nuCreate)(25, 100, 7000);
    CHECK(huge != 0);
    lib = GeodeUseLibrary("irlmp.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("irlmp.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    {
	int i;

	for (i = 0; i <= E_IASDISC; i++) {
	    if (i > E_IRDBADD && i < E_REGISTER)
		continue;
	    fn[i] = ProcGetLibraryEntry(lib, i);
	    CHECK(fn[i] != 0);
	}
    }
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

    Scenario();

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pb;
    Call(&c);
    if (fails) {
	printf("%d FAILED\n", fails);
	return 1;
    }
    printf("irlmpstack: ok\n");
    return 0;
}
