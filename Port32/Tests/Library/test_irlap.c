/*
 * test_irlap.c -- the IRLAP driver's wire layer and event dispatch
 * (Driver/Socket/IRLAP: irlapUtil.c, irlapTables.c, irlapEvent.c;
 * Port32/ABI.md 13ig).  The driver is loaded as a geode and driven through
 * the control hook of its strategy (irlapCtl.h); the test has its own
 * bitwise CRC and its own frame writer to check the driver's frames byte
 * by byte, reads them back, and goes through the tables of the asm: the
 * redundancy between the local event table and the lookup table, the
 * counts, the lookup of the events of the states.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <driver.h>
#include <geosdriver.h>
#include <Internal/socketDr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <termios.h>
#include <unistd.h>
#include <timer.h>

#include "irlapInt.h"
#include "irlapCtl.h"
#include "irlapNative.h"
#include <Internal/socketDr.h>
#include <thread.h>
#include <geode.h>

extern const unsigned char irlap_geode[], ansic_geode[], math_geode[], ui_geode[],
    config_geode[], color_geode[], stream_geode[], serial_geode[], netutils_geode[];
extern const unsigned long irlap_geode_size, ansic_geode_size, math_geode_size,
    ui_geode_size, config_geode_size, color_geode_size, stream_geode_size,
    serial_geode_size, netutils_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverStrategy *irlap;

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

/* ---- the references of the test ---- */

/* the check sequence bit by bit (reflected CRC-16, polynomial 0x8408) */
static unsigned RefFcs(unsigned fcs, const unsigned char *d, int n)
{
    int i, j;

    for (i = 0; i < n; i++) {
	fcs ^= d[i];
	for (j = 0; j < 8; j++)
	    fcs = (fcs & 1) ? (fcs >> 1) ^ 0x8408 : fcs >> 1;
    }
    return fcs & 0xffff;
}

static int RefEsc(unsigned char *o, const unsigned char *d, int n)
{
    int i, k = 0;

    for (i = 0; i < n; i++) {
	if (d[i] == 0xc0 || d[i] == 0xc1 || d[i] == 0x7d) {
	    o[k++] = 0x7d;
	    o[k++] = d[i] ^ 0x20;
	} else
	    o[k++] = d[i];
    }
    return k;
}

/* the frame as the spec says: BOFs, the escaped A C [seq] data fcs, EOF */
static int RefFrame(unsigned char *o, int numBof, int socket, int addr, int ctrl,
		    unsigned seq, const unsigned char *data, int len)
{
    unsigned char raw[1200];
    int n = 0, k = 0, i;
    unsigned fcs;

    raw[n++] = addr;
    raw[n++] = ctrl;
    if (socket && ((ctrl & 1) == 0 || (ctrl & ~0x10) == 0x03)) {
	raw[n++] = seq & 0xff;
	raw[n++] = seq >> 8;
    }
    memcpy(raw + n, data, len);
    n += len;
    fcs = ~RefFcs(0xffff, raw, n) & 0xffff;
    raw[n++] = fcs & 0xff;
    raw[n++] = fcs >> 8;
    for (i = 0; i < numBof + 1; i++)
	o[k++] = 0xc0;
    k += RefEsc(o + k, raw, n);
    o[k++] = 0xc1;
    return k;
}

static word DrvEncode(unsigned char *out, word size, int numBof, int socket,
		      int addr, int ctrl, unsigned seq, const unsigned char *data,
		      int len)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_ENCODE;
    c.p[0] = out;
    c.n[0] = size;
    c.n[1] = numBof;
    c.n[2] = socket;
    c.n[3] = addr;
    c.n[4] = ctrl;
    c.n[5] = seq;
    c.p[1] = (void *) data;
    c.n[6] = len;
    Call(&c);
    return (word) c.n[7];
}

typedef struct {
    const unsigned char *d;
    int n, at;
} MemSrc;

static int MemGet(void *ctx)
{
    MemSrc *m = ctx;

    return m->at < m->n ? m->d[m->at++] : -1;
}

/* a station that has the address connAddr and takes I frames of maxIn */
static void StationInit(IrlapStation *st, int connAddr, int maxIn)
{
    memset(st, 0, sizeof(*st));
    st->IS_connAddr = connAddr;
    st->IS_maxIFrameSizeIn = maxIn;
}

/* reads a frame through the driver; returns 0 or the condition + 1 */
static int DrvRead(IrlapStation *st, const unsigned char *in, int n,
		   unsigned char *data, word max, IrlapRxFrame *fr)
{
    IrlapCtl c;
    MemSrc m;
    IrlapByteSource src;

    m.d = in;
    m.n = n;
    m.at = 0;
    src.getByte = MemGet;
    src.ctx = &m;
    memset(&c, 0, sizeof(c));
    c.op = IRC_READ;
    c.p[0] = st;
    c.p[1] = &src;
    c.p[2] = data;
    c.n[0] = max;
    c.p[3] = fr;
    Call(&c);
    return c.n[1] ? (int) c.n[2] + 1 : 0;
}

static unsigned DrvFcs(unsigned init, const unsigned char *d, int n)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_FCS;
    c.p[0] = (void *) d;
    c.n[0] = n;
    c.n[1] = init;
    Call(&c);
    return (unsigned) c.n[2];
}

static void TestFcs(void)
{
    /* the first entries of the asm's fcsTable and its last one: the
     * check sequence of one byte from 0 is the table's entry */
    static const unsigned short asmTable[] = {
	0x0000, 0x1189, 0x2312, 0x329b, 0x4624, 0x57ad, 0x6536, 0x74bf,
	0x8c48, 0x9dc1, 0xaf5a, 0xbed3, 0xca6c, 0xdbe5, 0xe97e, 0xf8f7,
	0x1081, 0x0108 };
    unsigned i;
    unsigned char b;
    unsigned char ref[2] = { 0xff, 0xff };

    for (i = 0; i < sizeof(asmTable) / sizeof(asmTable[0]); i++) {
	b = i;
	CHECK(DrvFcs(0, &b, 1) == asmTable[i]);
    }
    b = 255;
    CHECK(DrvFcs(0, &b, 1) == 0x0f78);
    for (i = 0; i < 256; i++) {
	b = i;
	CHECK(DrvFcs(0xffff, &b, 1) == RefFcs(0xffff, &b, 1));
    }
    /* the check sequence of CRC-16/X25 of "123456789" is 0x906e inverted */
    CHECK(DrvFcs(0xffff, (const unsigned char *) "123456789", 9) == 0x6f91);
    /* the good residue: data and its inverted sequence */
    {
	unsigned char f[12];
	unsigned s;

	memcpy(f, "123456789", 9);
	s = ~DrvFcs(0xffff, f, 9) & 0xffff;
	f[9] = s & 0xff;
	f[10] = s >> 8;
	CHECK(DrvFcs(0xffff, f, 11) == IRLAP_PPP_GOOD_FCS);
    }
    (void) ref;
}

static void TestFrames(void)
{
    static const struct {
	int numBof, socket, addr, ctrl, len;
	unsigned seq;
	const char *name;
    } cases[] = {
	/* a discovery XID command (broadcast, P), no data */
	{ 0, 0, 0xff, 0x3f, 0, 0, "xid" },
	/* SNRM with 4 extra BOFs and some data */
	{ 4, 0, 0xff, 0x93, 30, 0, "snrm" },
	/* an RR response of a connection */
	{ 0, 0, 0x7e, 0x11, 0, 0, "rr" },
	/* an I frame of a socket client: the sequence word, data with the
	 * bytes that need an escape */
	{ 1, 1, 0x7e, 0x24, 40, 0x1234, "i socket" },
	/* an I frame of a native client: no sequence word */
	{ 1, 0, 0x7e, 0x24, 40, 0x1234, "i native" },
	/* UI frames: with the sequence word for a socket client */
	{ 0, 1, 0xff, 0x13, 20, 0xc0c1, "ui socket" },
	{ 0, 1, 0x7e, 0x03, 20, 0x7d7d, "ui socket 2" },
	/* a TEST command is a U frame without the sequence word */
	{ 0, 1, 0xff, 0xf3, 20, 0x1111, "test socket" },
	/* a frame of 700 data bytes */
	{ 2, 1, 0x7e, 0x00, 700, 0x0001, "big" },
    };
    unsigned i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
	unsigned char data[800], out[2000], ref[2000];
	int j, rl;
	word n;

	for (j = 0; j < cases[i].len; j++)
	    data[j] = (unsigned char) (j * 31 + 5);
	if (cases[i].len > 8) {
	    data[2] = 0xc0;
	    data[5] = 0xc1;
	    data[7] = 0x7d;
	}
	rl = RefFrame(ref, cases[i].numBof, cases[i].socket, cases[i].addr,
		      cases[i].ctrl, cases[i].seq, data, cases[i].len);
	n = DrvEncode(out, sizeof(out), cases[i].numBof, cases[i].socket,
		      cases[i].addr, cases[i].ctrl, cases[i].seq, data,
		      cases[i].len);
	if (n != rl || memcmp(out, ref, rl)) {
	    printf("frame %s: %d bytes, expected %d\n", cases[i].name, n, rl);
	}
	CHECK(n == rl);
	CHECK(n == rl && !memcmp(out, ref, rl));
	/* too small a buffer */
	CHECK(DrvEncode(out, n - 1, cases[i].numBof, cases[i].socket,
			cases[i].addr, cases[i].ctrl, cases[i].seq, data,
			cases[i].len) == 0);
	CHECK(DrvEncode(out, n, cases[i].numBof, cases[i].socket,
			cases[i].addr, cases[i].ctrl, cases[i].seq, data,
			cases[i].len) == n);
    }
}

static void TestRead(void)
{
    IrlapStation st;
    IrlapRxFrame fr;
    unsigned char data[300], out[900], in[900], rd[900];
    word n;
    int i, r;

    for (i = 0; i < 100; i++)
	data[i] = (unsigned char) (i * 3 + (i % 5 == 0 ? 0xc0 : 0));
    data[10] = 0x7d;
    data[11] = 0xc1;

    /* our address 0x22 (command bit clear): a response frame to us, I frame,
     * socket: the sequence word is the first two data bytes */
    StationInit(&st, 0x22, 128);
    n = DrvEncode(out, sizeof(out), 2, 1, 0x22 | 1, 0x24, 0xabcd, data, 100);
    CHECK(n > 100);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0);
    CHECK(fr.addr == 0x23 && fr.ctrl == 0x24);
    CHECK(fr.dataSize == 102);
    CHECK(rd[0] == 0xcd && rd[1] == 0xab);
    CHECK(!memcmp(rd + 2, data, 100));
    CHECK(st.IS_lastCField == 0x2324);
    CHECK(!fr.expedited);
    CHECK(fr.bufferSize == 128 + 4);

    /* broadcast address: accepted by any station; UI of a broadcast is not
     * expedited, UI of a connection is */
    n = DrvEncode(out, sizeof(out), 0, 1, 0xff, 0x13, 0x0102, data, 20);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0 && !fr.expedited && fr.dataSize == 22);
    n = DrvEncode(out, sizeof(out), 0, 1, 0x23, 0x03, 0x0102, data, 20);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0 && fr.expedited);

    /* a frame for another station */
    n = DrvEncode(out, sizeof(out), 0, 0, 0x44 | 1, 0x11, 0, NULL, 0);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_MISDELIVERED_FRAME + 1);

    /* an S frame with data is too big (the buffer of an S frame is the
     * check sequence) */
    n = DrvEncode(out, sizeof(out), 0, 0, 0x23, 0x11, 0, data, 3);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_FRAME_TOO_LARGE + 1);
    n = DrvEncode(out, sizeof(out), 0, 0, 0x23, 0x11, 0, NULL, 0);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0 && fr.dataSize == 0 && fr.bufferSize == IRLAP_S_FRAME_MAX_SIZE);

    /* a U frame (SNRM) of 101 - 2 bytes fits, 100 more does not */
    n = DrvEncode(out, sizeof(out), 0, 0, 0xff, 0x93, 0, data, 90);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0 && fr.dataSize == 90 && fr.bufferSize == IRLAP_U_FRAME_MAX_SIZE);
    n = DrvEncode(out, sizeof(out), 0, 0, 0xff, 0x93, 0, data, 100);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_FRAME_TOO_LARGE + 1);

    /* an I frame larger than the negotiated size: 128 + 2 + 2 is the limit
     * (data 128 + the sequence word, the check sequence) */
    memset(in, 0x55, sizeof(in));
    n = DrvEncode(out, sizeof(out), 0, 1, 0x23, 0x24, 1, in, 128);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == 0 && fr.dataSize == 130);
    n = DrvEncode(out, sizeof(out), 0, 1, 0x23, 0x24, 1, in, 129);
    r = DrvRead(&st, out, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_FRAME_TOO_LARGE + 1);

    /* a bad check sequence */
    n = DrvEncode(out, sizeof(out), 0, 0, 0x23, 0x24, 0, data, 20);
    memcpy(in, out, n);
    in[8] ^= 0x01;
    r = DrvRead(&st, in, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_CRC_CORRUPT_FRAME + 1);

    /* a BOF inside the frame, an EOF where the address belongs, no
     * check sequence, a closed stream */
    memcpy(in, out, n);
    in[6] = 0xc0;
    r = DrvRead(&st, in, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_BAD_FRAMING + 1);
    in[0] = 0xc1;
    r = DrvRead(&st, in, n, rd, sizeof(rd), &fr);
    CHECK(r == IC_FRAME_ABORTED + 1);
    in[0] = 0xc0;
    in[1] = 0x23;
    in[2] = 0x24;
    in[3] = 0xc1;
    r = DrvRead(&st, in, 4, rd, sizeof(rd), &fr);
    CHECK(r == IC_FRAME_TOO_SMALL + 1);
    r = DrvRead(&st, out, n - 3, rd, sizeof(rd), &fr);
    CHECK(r == IC_PORT_CLOSED + 1);
    r = DrvRead(&st, out, 0, rd, sizeof(rd), &fr);
    CHECK(r == IC_PORT_CLOSED + 1);

    /* an escaped address is data (0x7d 0xe3 is 0xc3?): 0x7d, 0xe0 is 0xc0
     * an escaped BOF, which the reader skips like a BOF */
    {
	unsigned char f[40];
	int k = 0;
	unsigned char hdr[2] = { 0xfe, 0x93 }, tl[2];
	unsigned s = ~RefFcs(0xffff, hdr, 2) & 0xffff;

	f[k++] = 0x7d;
	f[k++] = 0xe0;		/* escaped BOF: skipped */
	f[k++] = 0xc0;
	f[k++] = hdr[0];
	f[k++] = hdr[1];
	tl[0] = s & 0xff;
	tl[1] = s >> 8;
	k += RefEsc(f + k, tl, 2);
	f[k++] = 0xc1;
	r = DrvRead(&st, f, k, rd, sizeof(rd), &fr);
	CHECK(r == 0 && fr.addr == 0xfe && fr.ctrl == 0x93 && fr.dataSize == 0);
    }
}

/* the xorshift-free reference of IrlapGenerateRandom8: the algorithm of
 * the asm with 32 bit arithmetic */
static unsigned RefSeed;
static unsigned RefRand8(unsigned max)
{
    unsigned x, dx;
    int more;

    if (!max)
	return 0;
    RefSeed = (RefSeed * 0x4e6d) & 0xffff;
    x = RefSeed;
    x = ((x >> 4) | (x << 12)) & 0xffff;
    dx = (255 * max) & 0xffff;
    do {
	more = x > dx;
	x = (x - dx) & 0xffff;
    } while (more);
    x = (x + dx) & 0xffff;
    return x % max;
}

static void TestRandom(void)
{
    IrlapCtl c;
    int i;

    memset(&c, 0, sizeof(c));
    c.op = IRC_SEED;
    c.n[0] = 0x1234;
    Call(&c);
    RefSeed = 0x1234;
    for (i = 0; i < 300; i++) {
	unsigned max = (i % 13) ? (unsigned) (i * 7 % 255) : 255;

	memset(&c, 0, sizeof(c));
	c.op = IRC_RANDOM8;
	c.n[0] = max;
	Call(&c);
	CHECK(c.n[1] == RefRand8(max));
	CHECK(c.n[1] <= max || max == 0);
    }
    /* the connection addresses: 7 bits, not null, not broadcast */
    for (i = 0; i < 300; i++) {
	memset(&c, 0, sizeof(c));
	c.op = IRC_CONNADDR;
	Call(&c);
	CHECK(c.n[0] > 0 && c.n[0] < 128);
    }
    for (i = 0; i < 100; i++) {
	memset(&c, 0, sizeof(c));
	c.op = IRC_RANDOM32;
	Call(&c);
	CHECK((c.n[0] & 0xffffffffUL) != 0 && (c.n[0] & 0xffffffffUL) != 0xffffffffUL);
    }
    /* the same seed gives the same device addresses */
    {
	unsigned long a[4], b[4];

	for (i = 0; i < 2; i++) {
	    int k;

	    memset(&c, 0, sizeof(c));
	    c.op = IRC_SEED;
	    c.n[0] = 777;
	    Call(&c);
	    for (k = 0; k < 4; k++) {
		memset(&c, 0, sizeof(c));
		c.op = IRC_RANDOM32;
		Call(&c);
		if (i == 0)
		    a[k] = c.n[0];
		else
		    b[k] = c.n[0];
	    }
	}
	CHECK(!memcmp(a, b, sizeof(a)));
	CHECK(a[0] != a[1]);
    }
}

static int Lookup(IrlapStation *st, unsigned ev, unsigned *evOut)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_EVENT;
    c.p[0] = st;
    c.n[0] = ev;
    Call(&c);
    if (evOut)
	*evOut = (unsigned) c.n[2];
    return (int) (long) c.n[1];
}

static void TestTables(void)
{
    IrlapCtl c;
    unsigned s, i, total = 0, sniffState;
    const word *lookup = NULL;
    const byte *localTab = NULL;

    memset(&c, 0, sizeof(c));
    c.op = IRC_EVENT_COUNTS;
    c.n[0] = 0;
    Call(&c);
    CHECK(c.n[5] == 147);
    lookup = c.p[1];
    localTab = c.p[2];
    for (s = 0; s < IMS_COUNT; s++) {
	unsigned start, nlocal, nall;

	memset(&c, 0, sizeof(c));
	c.op = IRC_EVENT_COUNTS;
	c.n[0] = s;
	Call(&c);
	start = c.n[3];
	nlocal = c.n[4];
	nall = c.n[2];
	CHECK(c.n[1] == nlocal);
	CHECK(start == total);
	total += nall;
	/* the local events: each one is accepted by the state's row (the
	 * redundancy in the asm's tables), none twice.  The exception are the
	 * sniff states IMS_POUT, IMS_SNIFF and IMS_SLEEP of the asm: their rows
	 * accept the timer bits SENSE, SNIFF and SLEEP, their lookup events are
	 * ITEV_P, which is what irlapSniff.asm posts; the row refuses it, the
	 * timer events of these states are dropped (checked in TestEvents) */
	sniffState = (s == IMS_POUT || s == IMS_SNIFF || s == IMS_SLEEP);
	for (i = 0; i < (sniffState ? 0 : nlocal); i++) {
	    unsigned ev = lookup[start + i], hi = ev >> 8, lo = ev & 0xff;
	    unsigned j;

	    CHECK(hi & 0x80);
	    CHECK((hi & 0x7f) <= 3);
	    if (!(localTab[s * 4 + (hi & 0x7f)] & lo))
		printf("state %u: local event %04x not in its row\n", s, ev);
	    CHECK(localTab[s * 4 + (hi & 0x7f)] & lo);
	    for (j = i + 1; j < nlocal; j++)
		CHECK(lookup[start + j] != ev);
	}
	/* and every bit the row accepts has an event, but for those the asm
	 * lists without one (the state does not use it) */
	for (i = 0; i < (sniffState ? 0 : 4); i++) {
	    unsigned bit, row = localTab[s * 4 + i];

	    for (bit = 0x80; bit; bit >>= 1) {
		unsigned j, found = 0;

		if (!(row & bit))
		    continue;
		for (j = 0; j < nlocal; j++)
		    if (lookup[start + j] == ((0x80u | i) << 8 | bit))
			found = 1;
		/* ILBV_SXCHG_REQ, IRV_STATUS and the one of IMS_NDM/FLUSH are
		 * accepted by the row, and have an event too */
		if (!found)
		    printf("state %u: row %u bit %02x without event\n", s, i, bit);
		CHECK(found);
	    }
	}
	/* the external events: a received frame, command or response */
	for (i = nlocal; i < nall; i++) {
	    unsigned hi = lookup[start + i] >> 8;

	    CHECK(!(hi & 0x80) && (hi & ~0x41) == 0);
	}
    }
    CHECK(total == 147);
}

static void TestEvents(void)
{
    IrlapStation st;
    unsigned ev;

    StationInit(&st, 0x22, 128);
    /* NDM: the requests are accepted; the first one of the table */
    st.IS_state = IMS_NDM;
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DISCOVERY, NULL) == 0);
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_CONNECT, NULL) == 1);
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DATA, NULL) == 5);
    CHECK(Lookup(&st, (ILE_LOCAL_BUSY << 8) | ILBV_CLEARED, NULL) == 6);
    /* not a request of NDM, not a local event of NDM */
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_RESET, NULL) == IRLAP_NOT_APPLICABLE);
    CHECK(Lookup(&st, (ILE_TIME_EXPIRE << 8) | ITEV_P, NULL) == IRLAP_NOT_APPLICABLE);
    /* a data request is refused while the remote is busy, unless the
     * station is going away in NDM */
    st.IS_status = ISS_REMOTE_BUSY;
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DATA, NULL) == IRLAP_NOT_APPLICABLE);
    st.IS_status = ISS_REMOTE_BUSY | ISS_GOING_AWAY;
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DATA, NULL) == 5);
    st.IS_state = IMS_XMIT_P;
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DATA, NULL) == IRLAP_NOT_APPLICABLE);
    st.IS_status = 0;
    CHECK(Lookup(&st, (ILE_REQUEST << 8) | IRV_DATA, NULL) == 26);
    CHECK(Lookup(&st, (ILE_TIME_EXPIRE << 8) | ITEV_P, NULL) == 30);
    /* the control events are the driver's */
    CHECK(Lookup(&st, (ILE_CONTROL << 8) | 0, NULL) == IRLAP_NOT_APPLICABLE);

    /* external events of NDM: a XID command with the P bit (0x2f | 0x10),
     * the broadcast command */
    st.IS_state = IMS_NDM;
    CHECK(Lookup(&st, (IEE_RECV_CMD << 8) | 0x3f, NULL) == 7);
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | 0xbf, NULL) == 8);
    CHECK(Lookup(&st, (IEE_RECV_CMD << 8) | 0x93, NULL) == 9);
    /* a XID command without the P bit is nothing NDM knows */
    CHECK(Lookup(&st, (IEE_RECV_CMD << 8) | 0x2f, NULL) == IRLAP_DEFAULT_HANDLING);
    /* a state without external events */
    st.IS_state = IMS_XMIT_P;
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | 0x11, NULL) == IRLAP_DEFAULT_HANDLING);

    /* RECV_P (events 33..48: the externals from 35): an I frame response
     * with Ns = Vr is event 35 (no P/F) or 36; Ns and Nr are stripped */
    st.IS_state = IMS_RECV_P;
    st.IS_vr = 3 << 5;			/* Vr = 3 */
    st.IS_vs = 2 << 1;			/* Vs = 2 */
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | (3 << 1) | (2 << 5), &ev) == 35);
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | (3 << 1) | (2 << 5) | 0x10, &ev) == 36);
    /* an RR response with Nr = Vs and P/F */
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | ISR_RR_RSP | 0x10 | (2 << 5), &ev) == 40);
    /* an I frame with Ns != Vr outside the window: the invalid-sequence
     * event (RECV_P's 46), the event word changed */
    st.IS_status = 0;
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | (5 << 1) | (2 << 5) | 0x10, &ev) == 47);
    CHECK(ev == (unsigned) ((IEE_RECV_RSP | IEI_SEQINVALID) << 8));
    CHECK(st.IS_status & ISS_XMIT_FLAG);
    /* ... within the window it is the frame's own event */
    st.IS_store[5].IW_flags = IWF_NS_RANGE;
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | (5 << 1) | (2 << 5), &ev) == 35);
    /* an RR response with Nr that is neither Vs nor an unacked window */
    st.IS_status = 0;
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | ISR_RR_RSP | (6 << 5), &ev) ==
	  IRLAP_DEFAULT_HANDLING);
    CHECK(!(st.IS_status & ISS_XMIT_FLAG));
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | ISR_RR_RSP | 0x10 | (6 << 5), &ev) == 47);
    CHECK(st.IS_status & ISS_XMIT_FLAG);
    st.IS_store[6].IW_flags = IWF_VALID;
    CHECK(Lookup(&st, (IEE_RECV_RSP << 8) | ISR_RR_RSP | 0x10 | (6 << 5), &ev) == 40);
    /* the RR counter: counted for S frames, cleared by an I frame */
    st.IS_rr = 0;
    Lookup(&st, (IEE_RECV_RSP << 8) | ISR_RR_RSP | 0x10 | (6 << 5), &ev);
    CHECK(st.IS_rr == 1);
    Lookup(&st, (IEE_RECV_RSP << 8) | (3 << 1) | (2 << 5), &ev);
    CHECK(st.IS_rr == 0);

    /* the sniff states: the asm drops their timer events (see TestTables) */
    st.IS_state = IMS_POUT;
    CHECK(Lookup(&st, (ILE_TIME_EXPIRE << 8) | ITEV_P, NULL) == IRLAP_NOT_APPLICABLE);
    CHECK(Lookup(&st, (ILE_TIME_EXPIRE << 8) | ITEV_SENSE, NULL) == IRLAP_NOT_APPLICABLE);
    st.IS_state = IMS_SNIFF;
    CHECK(Lookup(&st, (ILE_TIME_EXPIRE << 8) | ITEV_P, NULL) == IRLAP_NOT_APPLICABLE);
    CHECK(Lookup(&st, (IEE_RECV_CMD << 8) | 0x93, NULL) == 139);

    /* an unknown control field */
    {
	IrlapCtl c;
	static const unsigned char known[] = {
	    0x83, 0x43, 0x03, 0x2f, 0xe3, 0x4f, 0xcf, 0x63, 0x87, 0x0f, 0xaf,
	    0x01, 0x05, 0x09, 0x0d, 0x00 };
	unsigned k;

	for (k = 0; k < 256; k++) {
	    unsigned j, isKnown = 0;

	    for (j = 0; j < sizeof(known); j++)
		if (known[j] == (k & ~0x10u))
		    isKnown = 1;
	    memset(&c, 0, sizeof(c));
	    c.op = IRC_CHECK_FRAME;
	    c.n[0] = k;
	    Call(&c);
	    CHECK(!!c.n[1] == !isKnown);
	}
    }
}

/* ---- the negotiation ---- */

static void ParamsInit(unsigned char *buf, int *n, int baud, int turn, int data,
		       int win, int bof, int minTurn, int link)
{
    static const unsigned char ids[7] = { 0x01, 0x82, 0x83, 0x84, 0x85, 0x86, 0x08 };
    int v[7], i;

    v[0] = baud;
    v[1] = turn;
    v[2] = data;
    v[3] = win;
    v[4] = bof;
    v[5] = minTurn;
    v[6] = link;
    for (i = 0; i < 7; i++) {
	buf[i * 3] = ids[i];
	buf[i * 3 + 1] = 1;
	buf[i * 3 + 2] = v[i];
    }
    *n = 21;
}

static int DrvNegotiate(IrlapStation *st, const unsigned char *p, int n)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_NEGOTIATE;
    c.p[0] = st;
    c.p[1] = (void *) p;
    c.n[0] = n;
    Call(&c);
    return !!c.n[1];
}

static void TestNegotiate(void)
{
    IrlapStation st;
    IrlapCtl c;
    unsigned char p[64], out[32];
    int n, i;

    /* A: the defaults against a remote that offers everything, at 9600 bps:
     * the line capacity (360 bytes) takes the window to 4 frames of 64 */
    StationInit(&st, 0, 128);
    memset(&c, 0, sizeof(c));
    c.op = IRC_DEFAULT_PARAMS;
    c.p[0] = &st;
    Call(&c);
    CHECK(st.IS_connectionParams.ICP_baudRate == 0x02);
    CHECK(st.IS_connectionParams.ICP_numBof == 0x08);
    ParamsInit(p, &n, 0x3f, 0x7f, 0x3f, 0x7f, 0xff, 0xff, 0xff);
    CHECK(DrvNegotiate(&st, p, n) == 0);
    CHECK(st.IS_baudRate == 12);
    CHECK(st.IS_linkDisconnect == 180);
    CHECK(st.IS_maxTurnAround == 30);
    CHECK(st.IS_remoteMaxTurnAround == 30);
    CHECK(st.IS_minTurnAround == 0);
    CHECK(st.IS_remoteMinTurnAround == 2);
    CHECK(st.IS_numBofComputed == 0);
    CHECK(st.IS_remoteNumBofComputed == 0);
    CHECK(st.IS_maxIFrameSize == 64);
    CHECK(st.IS_connectionParams.ICP_dataSize == 0x01);
    CHECK(st.IS_remoteMaxWindows == 4);
    CHECK(st.IS_connectionParams.ICP_windowSize == 0x0f);
    CHECK(st.IS_maxIFrameSizeIn == 64);
    CHECK(st.IS_maxWindows == 1);
    CHECK(st.IS_connectionParams.ICP_windowSizeIn == 0x01);
    CHECK(st.IS_connectionParams.ICP_dataSizeIn == 0x01);
    CHECK(st.IS_connectionParams.ICP_baudRate == 0x02);

    /* with the command/response bit set (a primary) the remote's line
     * capacity is not calculated: the window we accept stays */
    StationInit(&st, 1, 128);
    memset(&c, 0, sizeof(c));
    c.op = IRC_DEFAULT_PARAMS;
    c.p[0] = &st;
    Call(&c);
    st.IS_connectionParams.ICP_windowSizeIn = 0x7f;
    st.IS_connectionParams.ICP_dataSizeIn = 0x3f;
    CHECK(DrvNegotiate(&st, p, n) == 0);
    CHECK(st.IS_maxWindows == 7);
    CHECK(st.IS_maxIFrameSizeIn == 2048);

    /* B: 115200 bps: the maximum turnaround time decides the capacity */
    StationInit(&st, 0, 128);
    st.IS_connectionParams.ICP_baudRate = 0x22;
    st.IS_connectionParams.ICP_maxTurnAround = 0x04;
    st.IS_connectionParams.ICP_minTurnAround = 0x80;
    st.IS_connectionParams.ICP_numBof = 0x20;
    st.IS_connectionParams.ICP_dataSizeIn = 0x20;
    st.IS_connectionParams.ICP_windowSizeIn = 0x40;
    st.IS_connectionParams.ICP_linkDisconnect = 0xff;
    ParamsInit(p, &n, 0x3f, 0x08, 0x3f, 0x7f, 0x02, 0x01, 0x80);
    CHECK(DrvNegotiate(&st, p, n) == 0);
    CHECK(st.IS_baudRate == 1);
    CHECK(st.IS_linkDisconnect == 2400);
    CHECK(st.IS_maxTurnAround == 3);
    CHECK(st.IS_remoteMaxTurnAround == 6);
    CHECK(st.IS_minTurnAround == 2);
    CHECK(st.IS_remoteMinTurnAround == 0);
    CHECK(st.IS_numBofComputed == 24);
    CHECK(st.IS_remoteNumBofComputed == 2);
    CHECK(st.IS_maxIFrameSize == 64);
    CHECK(st.IS_remoteMaxWindows == 2);
    CHECK(st.IS_connectionParams.ICP_windowSize == 0x03);
    CHECK(st.IS_maxIFrameSizeIn == 64);
    CHECK(st.IS_maxWindows == 7);
    CHECK(st.IS_connectionParams.ICP_windowSizeIn == 0x7f);

    /* a maximum turnaround time that is not in the table at 115200 bps
     * (10 ms, 5 ms) becomes 3 ticks */
    for (i = 0; i < 2; i++) {
	StationInit(&st, 0, 128);
	st.IS_connectionParams.ICP_baudRate = 0x22;
	st.IS_connectionParams.ICP_maxTurnAround = 0x01;
	st.IS_connectionParams.ICP_dataSizeIn = 0x01;
	st.IS_connectionParams.ICP_windowSizeIn = 0x01;
	st.IS_connectionParams.ICP_numBof = 0x08;
	st.IS_connectionParams.ICP_minTurnAround = 0x01;
	st.IS_connectionParams.ICP_linkDisconnect = 0x01;
	ParamsInit(p, &n, 0x3f, i ? 0x40 : 0x20, 0x3f, 0x7f, 0xff, 0xff, 0xff);
	CHECK(DrvNegotiate(&st, p, n) == 0);
	CHECK(st.IS_baudRate == 1);
	CHECK(st.IS_maxTurnAround == 3);
    }

    /* a parameter that the frame lacks: failed; other parameters in between
     * with other lengths are skipped */
    StationInit(&st, 0, 128);
    memset(&c, 0, sizeof(c));
    c.op = IRC_DEFAULT_PARAMS;
    c.p[0] = &st;
    Call(&c);
    ParamsInit(p, &n, 0x3f, 0x7f, 0x3f, 0x7f, 0xff, 0xff, 0xff);
    CHECK(DrvNegotiate(&st, p, 18) == 1);	/* the link disconnect time is cut off */
    CHECK(DrvNegotiate(&st, p, 20) == 1);	/* its value is cut off */
    memmove(p + 5, p, 21);
    p[0] = 0x10;
    p[1] = 3;
    p[2] = p[3] = p[4] = 0;
    memset(&c, 0, sizeof(c));
    c.op = IRC_DEFAULT_PARAMS;
    c.p[0] = &st;
    Call(&c);
    CHECK(DrvNegotiate(&st, p, 26) == 0);
    CHECK(st.IS_baudRate == 12);

    /* the parameters of the local side */
    StationInit(&st, 0, 128);
    memset(&c, 0, sizeof(c));
    c.op = IRC_DEFAULT_PARAMS;
    c.p[0] = &st;
    Call(&c);
    st.IS_connectionParams.ICP_dataSize = 0x55;	/* the Out masks are not sent */
    st.IS_connectionParams.ICP_windowSize = 0x66;
    memset(&c, 0, sizeof(c));
    c.op = IRC_GET_PARAMS;
    c.p[0] = &st;
    c.p[1] = out;
    Call(&c);
    CHECK(c.n[0] == 21);
    {
	static const unsigned char want[21] = {
	    0x01, 1, 0x02, 0x82, 1, 0x01, 0x83, 1, 0x01, 0x84, 1, 0x01,
	    0x85, 1, 0x08, 0x86, 1, 0x01, 0x08, 1, 0x01
	};

	CHECK(memcmp(out, want, 21) == 0);
    }

    /* the mask of a value: the bit of its place and all below; the window
     * sizes 7 appear twice (the first place counts) */
    {
	static const struct { int tab, val, mask, found; } t[] = {
	    { 0, 64, 0x01, 1 }, { 0, 128, 0x03, 1 }, { 0, 2048, 0x3f, 1 },
	    { 1, 1, 0x01, 1 }, { 1, 4, 0x0f, 1 }, { 1, 7, 0x7f, 1 },
	    { 0, 100, 0xff, 0 }, { 1, 8, 0xff, 0 }
	};

	for (i = 0; i < 8; i++) {
	    memset(&c, 0, sizeof(c));
	    c.op = IRC_PARAM_MASK;
	    c.n[0] = t[i].tab;
	    c.n[1] = t[i].val;
	    Call(&c);
	    CHECK(!!c.n[3] == t[i].found);
	    CHECK(c.n[2] == (unsigned) t[i].mask);
	}
    }
}

/* ---- the machine: two stations on a wire with a clock ---- */

#define MAXWIRE 32
#define MAXTIMER 16

typedef struct Node Node;
typedef struct {
    Node *to;
    unsigned char bytes[1200];
    int n;
} WireFrame;
typedef struct {
    int active;
    unsigned long token;
    unsigned kind;
    unsigned long due;
    Node *node;
} VTimer;
struct Node {
    IrlapStation st;
    Node *peer;
    int id;
    int nInd, nDiscInd, nDiscConf, lastFlags;
    IrlapDiscoveryLog lastLog;
    int confEntries;
    int nUnacked, unackedSize, unackedFirst;
    unsigned char rx[4000];
    int rxLen, nData, nUnit, nReset;
    int drop, nTx, nConnInd, nConnConf, nDisc, lastCondition, nStatus;
    unsigned long indDev;
    IrlapConnectionParams indParams;
    IrlapDiscoveryLog confLog[16];
};
static WireFrame wire[MAXWIRE];
static int nWire, wireSent;
static VTimer timers[MAXTIMER];
static unsigned long clockTicks, nextToken;
static unsigned long sleptTicks;

static Boolean EnvWrite(void *ctx, const byte *buf, word len)
{
    Node *n = ctx;

    CHECK(nWire < MAXWIRE && len <= sizeof(wire[0].bytes));
    n->nTx++;
    if (n->drop) {
	return FALSE;
    }
    wire[nWire].to = n->peer;
    memcpy(wire[nWire].bytes, buf, len);
    wire[nWire].n = len;
    nWire++;
    wireSent++;
    return FALSE;
}

static dword EnvTimerStart(void *ctx, byte kind, word ticks)
{
    int i;

    for (i = 0; i < MAXTIMER; i++) {
	if (!timers[i].active) {
	    timers[i].active = 1;
	    timers[i].token = ++nextToken;
	    timers[i].kind = kind;
	    timers[i].due = clockTicks + ticks;
	    timers[i].node = ctx;
	    return timers[i].token;
	}
    }
    CHECK(0);
    return 0;
}

static void EnvTimerStop(void *ctx, dword token)
{
    int i;

    (void) ctx;
    for (i = 0; i < MAXTIMER; i++) {
	if (timers[i].active && timers[i].token == token) {
	    timers[i].active = 0;
	}
    }
}

static dword EnvCount(void *ctx)
{
    (void) ctx;
    return (dword) clockTicks;
}

static Boolean EnvBusy(void *ctx)
{
    (void) ctx;
    return FALSE;
}

static void EnvIndicate(void *ctx, const IrlapIndication *ind)
{
    Node *n = ctx;

    n->nInd++;
    if (ind->type == NII_CONNECT_INDICATION || ind->type == NII_CONNECT_CONFIRMATION) {
	if (ind->type == NII_CONNECT_INDICATION) {
	    n->nConnInd++;
	} else {
	    n->nConnConf++;
	}
	n->indDev = ind->devAddr;
	if (ind->params) {
	    n->indParams = *ind->params;
	}
    } else if (ind->type == NII_DISCONNECT_INDICATION) {
	n->nDisc++;
	n->nUnacked = ind->nUnacked;
	if (ind->nUnacked) {
	    n->unackedSize = ind->unacked[0].size;
	    n->unackedFirst = ind->unacked[0].data[0];
	}
	n->lastCondition = ind->condition;
    } else if (ind->type == NII_STATUS_INDICATION) {
	n->nStatus++;
    } else if (ind->type == NII_DATA_INDICATION || ind->type == NII_UNITDATA_INDICATION) {
	if (ind->type == NII_DATA_INDICATION) {
	    n->nData++;
	} else {
	    n->nUnit++;
	}
	if (n->rxLen + ind->dataSize <= (int) sizeof(n->rx)) {
	    memcpy(n->rx + n->rxLen, ind->data, ind->dataSize);
	    n->rxLen += ind->dataSize;
	}
    } else if (ind->type == NII_RESET_INDICATION || ind->type == NII_RESET_CONFIRMATION) {
	n->nReset++;
    }
    if (ind->type == NII_DISCOVERY_INDICATION) {
	n->nDiscInd++;
	n->lastFlags = ind->flags;
	if (ind->log) {
	    n->lastLog = *ind->log;
	}
    } else if (ind->type == NII_DISCOVERY_CONFIRMATION) {
	n->nDiscConf++;
	n->confEntries = ind->block ? ind->block->DLB_lastIndex : -1;
	if (ind->block) {
	    memcpy(n->confLog, ind->block->DLB_log,
		   sizeof(IrlapDiscoveryLog) * ind->block->DLB_lastIndex);
	}
    }
}

static void EnvSleep(void *ctx, word ticks)
{
    (void) ctx;
    sleptTicks += ticks;
}

static void EnvBaud(void *ctx, word baud)
{
    (void) ctx;
    (void) baud;
}

static void StPost(Node *n, int op, unsigned long a, unsigned long b,
		   unsigned long c2, void *p1)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = op;
    c.p[0] = &n->st;
    c.p[1] = p1;
    c.n[0] = a;
    c.n[1] = b;
    c.n[2] = c2;
    Call(&c);
}

static void NodeInit(Node *n, Node *peer, int id, unsigned long dev)
{
    IrlapEnv env;
    IrlapCtl c;

    memset(n, 0, sizeof(*n));
    n->peer = peer;
    n->id = id;
    memset(&env, 0, sizeof(env));
    env.ctx = n;
    env.write = EnvWrite;
    env.timerStart = EnvTimerStart;
    env.timerStop = EnvTimerStop;
    env.getCount = EnvCount;
    env.mediaBusy = EnvBusy;
    env.indicate = EnvIndicate;
    env.sleep = EnvSleep;
    env.setBaud = EnvBaud;
    memset(&c, 0, sizeof(c));
    c.op = IRC_ST_INIT;
    c.p[0] = &n->st;
    c.p[1] = &env;
    c.n[0] = dev;
    Call(&c);
}

/* delivers the frames on the wire and runs the stations until quiet */
static void Pump(Node *a, Node *b)
{
    int rounds;

    for (rounds = 0; rounds < 100; rounds++) {
	int i, any = 0;
	IrlapCtl c;

	for (i = 0; i < 2; i++) {
	    Node *n = i ? b : a;

	    memset(&c, 0, sizeof(c));
	    c.op = IRC_ST_RUN;
	    c.p[0] = &n->st;
	    Call(&c);
	    if (c.n[0]) {
		any = 1;
	    }
	}
	if (nWire) {
	    int k, count = nWire;
	    WireFrame f[MAXWIRE];

	    memcpy(f, wire, sizeof(f));
	    nWire = 0;
	    for (k = 0; k < count; k++) {
		IrlapRxFrame fr;
		unsigned char data[1100];

		if (DrvRead(&f[k].to->st, f[k].bytes, f[k].n, data, 1100, &fr)) {
		    CHECK(0);
		    continue;
		}
		StPost(f[k].to, IRC_ST_FRAME, fr.addr, fr.ctrl, fr.dataSize, data);
	    }
	    any = 1;
	}
	if (!any) {
	    return;
	}
    }
    CHECK(0);	/* does not come to rest */
}

/* the clock: ticks later, the timers that run out post their events */
static void Advance(Node *a, Node *b, unsigned ticks)
{
    while (ticks--) {
	int i;

	clockTicks++;
	for (i = 0; i < MAXTIMER; i++) {
	    if (timers[i].active && timers[i].due <= clockTicks) {
		timers[i].active = 0;
		StPost(timers[i].node, IRC_ST_TIMER, timers[i].kind, 0, 0, NULL);
		Pump(a, b);
	    }
	}
    }
}

static void StLocal(Node *n, unsigned code, unsigned cx, unsigned long dxbp)
{
    StPost(n, IRC_ST_LOCAL, code, cx, dxbp, NULL);
}

static void TestDiscovery(void)
{
    static Node a, b;
    unsigned i;
    unsigned char fake[1];

    (void) fake;
    clockTicks = 1000;
    nextToken = 0;
    memset(timers, 0, sizeof(timers));
    nWire = 0;
    NodeInit(&a, &b, 1, 0x11111111UL);
    NodeInit(&b, &a, 2, 0x22222222UL);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.st.IS_baudRate == IRLAP_SB_9600);
    CHECK(a.st.IS_numBof == 10);
    CHECK(a.st.IS_retryN1 == 3 && a.st.IS_retryN2 == 5 && a.st.IS_retryN3 == 4);
    CHECK(a.st.IS_maxIFrameSizeIn == 388);
    for (i = 0; i < 23; i++) {
	a.st.IS_discoveryXIDFrame.IDXF_discoveryInfo[i] = (unsigned char) ('A' + i);
	b.st.IS_discoveryXIDFrame.IDXF_discoveryInfo[i] = (unsigned char) ('a' + i);
    }
    {
	IrlapCtl sc;

	memset(&sc, 0, sizeof(sc));
	sc.op = IRC_SEED;
	sc.n[0] = 0x1234;
	Call(&sc);
    }

    /* one slot: the query frame goes out, the other answers at once */
    StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, 0, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_QUERY);
    CHECK(b.st.IS_state == IMS_REPLY);
    CHECK(b.st.IS_status & ISS_FRAME_SENT);
    CHECK(a.st.IS_discoveryLogBlock != NULL);
    CHECK(a.st.IS_discoveryLogBlock->DLB_lastIndex == 1);
    CHECK(a.st.IS_discoveryLogBlock->DLB_log[0].DL_devAddr == 0x22222222UL);
    CHECK(a.st.IS_discoveryLogBlock->DLB_log[0].DL_flags ==
	  (unsigned) (DLF_VALID | DLF_SOLICITED | DLF_REMOTE | (23 << 4)));
    CHECK(memcmp(a.st.IS_discoveryLogBlock->DLB_log[0].DL_info,
		 "abcdefghijklmnopqrstuvw", 23) == 0);
    CHECK(a.st.IS_discoveryLogBlock->DLB_flags & DBF_LOG_RCVD);
    Advance(&a, &b, 3);			/* the slot time is out: the last frame */
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(b.st.IS_state == IMS_NDM);
    CHECK(a.nDiscConf == 1 && a.confEntries == 1);
    CHECK(a.confLog[0].DL_devAddr == 0x22222222UL);
    CHECK(b.nDiscInd == 1);
    CHECK(b.lastFlags == (DLF_VALID | DLF_REMOTE));
    CHECK(b.lastLog.DL_devAddr == 0x11111111UL);
    CHECK(memcmp(b.lastLog.DL_info, "ABCDEFGHIJKLMNOPQRSTUVW", 23) == 0);

    /* eight slots: the other picks one, answers in it, is logged once */
    a.nDiscConf = b.nDiscInd = 0;
    StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, 2, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_QUERY);
    CHECK(b.st.IS_state == IMS_REPLY);
    CHECK(b.st.IS_discoveryXIDFrame.IDXF_slotNumber < 8);
    Advance(&a, &b, 8 * 3 + 2);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.nDiscConf == 1);
    CHECK(a.confEntries == 1);
    CHECK(b.st.IS_state == IMS_NDM);
    CHECK(b.nDiscInd == 1);

    /* a request while the machine is in QUERY waits until it is back in NDM */
    a.nDiscConf = 0;
    StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, 0, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_QUERY);
    StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, 0, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_QUERY);
    CHECK(a.st.IS_queue.nPending == 1);
    Advance(&a, &b, 3);
    CHECK(a.nDiscConf == 1);
    CHECK(a.st.IS_state == IMS_QUERY);	/* the second request has begun */
    CHECK(a.st.IS_queue.nPending == 0);
    Advance(&a, &b, 3);
    CHECK(a.nDiscConf == 2);
    CHECK(a.st.IS_state == IMS_NDM);

    /* the line is busy after a receipt: the media busy indication */
    {
	int before = a.nDiscInd;

	a.st.IS_lastReceiptTime = clockTicks - 5;
	a.st.IS_env.getCount = EnvCount;
	StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, 0, 0);
	Pump(&a, &b);
	CHECK(a.st.IS_state == IMS_NDM);
	CHECK(a.nDiscInd == before + 1);
	CHECK(a.lastFlags == DLF_MEDIA_BUSY);
	/* (an env that says nothing is busy: the check is by the time) */
    }

    /* address resolution: the addressed station takes a new address */
    a.st.IS_lastReceiptTime = 0;
    {
	unsigned long old = b.st.IS_devAddr;

	StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCOVERY, (IDT_ADDRESS_RESOLUTION << 8) | 0, old);
	Pump(&a, &b);
	CHECK(b.st.IS_devAddr != old);
	CHECK(a.st.IS_discoveryLogBlock->DLB_lastIndex == 1);
	CHECK(a.st.IS_discoveryLogBlock->DLB_log[0].DL_devAddr == b.st.IS_devAddr);
	Advance(&a, &b, 3);
	CHECK(a.st.IS_state == IMS_NDM);
    }

    /* a test frame is answered with the addresses swapped */
    {
	unsigned char tf[20], data[1100];
	unsigned long dev = b.st.IS_devAddr, src = 0xcafe0001UL;
	IrlapRxFrame fr;

	memcpy(tf, &src, 4);
	memcpy(tf + 4, &dev, 4);
	memcpy(tf + 8, "ping", 4);
	sleptTicks = 0;
	nWire = 0;
	StPost(&b, IRC_ST_FRAME, 0xff, 0xf3, 12, tf);
	{
	    IrlapCtl c;

	    memset(&c, 0, sizeof(c));
	    c.op = IRC_ST_RUN;
	    c.p[0] = &b.st;
	    Call(&c);
	}
	CHECK(nWire == 1);
	CHECK(sleptTicks >= 2);
	CHECK(DrvRead(&a.st, wire[0].bytes, wire[0].n, data, 1100, &fr) == 0);
	CHECK(fr.addr == 0xfe);
	CHECK(fr.ctrl == 0xf3);
	CHECK(fr.dataSize == 12);
	CHECK(memcmp(data, &dev, 4) == 0);
	CHECK(memcmp(data + 4, &src, 4) == 0);
	CHECK(memcmp(data + 8, "ping", 4) == 0);
	nWire = 0;
	/* not for us: no answer */
	dev = 0x99999999UL;
	memcpy(tf + 4, &dev, 4);
	StPost(&b, IRC_ST_FRAME, 0xff, 0xf3, 12, tf);
	{
	    IrlapCtl c;

	    memset(&c, 0, sizeof(c));
	    c.op = IRC_ST_RUN;
	    c.p[0] = &b.st;
	    Call(&c);
	}
	CHECK(nWire == 0);
    }
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void StLocalData(Node *n, unsigned code, unsigned cx, const void *data,
			int len)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_ST_LOCAL_DATA;
    c.p[0] = &n->st;
    c.n[0] = code;
    c.n[1] = cx;
    c.p[1] = (void *) data;
    c.n[3] = len;
    Call(&c);
}

static void ConnectRequest(Node *n, unsigned long dest)
{
    IrlapQos q;

    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = dest;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StLocalData(n, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
}

static void ConnectResponse(Node *n)
{
    IrlapQos q;

    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StLocalData(n, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
}

static void ConnReset(Node *a, Node *b)
{
    clockTicks = 5000;
    memset(timers, 0, sizeof(timers));
    nWire = 0;
    NodeInit(a, b, 1, 0x11111111UL);
    NodeInit(b, a, 2, 0x22222222UL);
}

static void TestConnect(void)
{
    static Node a, b;
    IrlapRxFrame fr;
    unsigned char data[1100];
    int i;

    /* the usual connection: SNRM, indication, response, UA, the first poll */
    ConnReset(&a, &b);
    ConnectRequest(&a, 0x22222222UL);
    {
	IrlapCtl c;

	memset(&c, 0, sizeof(c));
	c.op = IRC_ST_RUN;
	c.p[0] = &a.st;
	Call(&c);
    }
    CHECK(a.st.IS_state == IMS_SETUP);
    CHECK(nWire == 1);
    CHECK(DrvRead(&b.st, wire[0].bytes, wire[0].n, data, 1100, &fr) == 0);
    CHECK(fr.addr == 0xff && fr.ctrl == 0x93);
    CHECK(fr.dataSize == 30);
    CHECK((data[8] & 1) == 1 && data[8] != 0xff);
    CHECK(a.st.IS_connAddr == data[8]);
    CHECK(data[9] == 0x01 && data[10] == 1 && data[11] == 0x02);	/* 9600 bps */
    CHECK(data[12] == 0x82 && data[21] == 0x85);
    CHECK(data[27] == 0x08 && data[29] == 0x01);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_CONN);
    CHECK(b.nConnInd == 1 && b.indDev == 0x11111111UL);
    CHECK(b.st.IS_connAddr == (a.st.IS_connAddr & ~1));
    CHECK(b.st.IS_baudRate == IRLAP_SB_9600);
    CHECK(b.st.IS_maxIFrameSize == 64 && b.st.IS_maxIFrameSizeIn == 64);
    CHECK(b.st.IS_remoteMaxWindows == 1 && b.st.IS_maxWindows == 1);
    CHECK(b.st.IS_linkDisconnect == 180);
    CHECK(b.st.IS_remoteSnrmFrame != NULL && b.st.IS_remoteSnrmSize == 30);
    ConnectResponse(&b);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_RECV_S);
    CHECK(a.st.IS_state == IMS_XMIT_P);
    CHECK(a.nConnConf == 1 && a.indDev == 0x11111111UL);
    CHECK(a.st.IS_baudRate == IRLAP_SB_9600);
    CHECK(a.st.IS_maxIFrameSize == 64);
    CHECK(a.st.IS_numBof == a.st.IS_numBofComputed);
    CHECK(b.st.IS_retryN2 == 6 && b.st.IS_retryN1 == 7 && b.st.IS_retryN3 == 3);
    CHECK(a.st.IS_fTimer == 0 && a.st.IS_pTimer != 0);	/* the RR answer moved the turn to the primary */
    CHECK(b.st.IS_pTimer != 0);		/* the WD timer */
    CHECK(b.st.IS_remoteSnrmFrame != NULL);	/* kept with the default parameters, as in the asm */
    CHECK(wireSent >= 3);

    /* both ask at the same time: the larger address stays primary */
    ConnReset(&a, &b);
    ConnectRequest(&a, 0x22222222UL);
    ConnectRequest(&b, 0x11111111UL);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_RECV_S);
    CHECK(b.st.IS_state == IMS_XMIT_P);
    CHECK(a.nConnConf == 1 && b.nConnConf == 1);
    CHECK(a.st.IS_status & ISS_YIELD_DATA_XMIT);
    CHECK(b.st.IS_connAddr & 1);
    CHECK(a.st.IS_connAddr == (b.st.IS_connAddr & ~1));

    /* nobody answers: five SNRM frames in all, then the connection failure */
    ConnReset(&a, &b);
    b.drop = a.drop = 1;
    ConnectRequest(&a, 0x22222222UL);
    Pump(&a, &b);
    CHECK(a.nTx == 1);
    for (i = 0; i < 4; i++) {
	Advance(&a, &b, 30);
	CHECK(a.st.IS_state == IMS_SETUP);
	CHECK(a.nTx == 2 + i);
    }
    Advance(&a, &b, 30);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.nTx == 5);
    CHECK(a.nDisc == 1 && a.lastCondition == IC_CONNECTION_FAILURE);

    /* the line is busy: no SNRM */
    ConnReset(&a, &b);
    a.st.IS_lastReceiptTime = clockTicks - 5;
    ConnectRequest(&a, 0x22222222UL);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.nTx == 0);
    CHECK(a.nDisc == 1 && a.lastCondition == IC_MEDIA_BUSY);

    /* the client refuses: DM, and the requester is told */
    ConnReset(&a, &b);
    ConnectRequest(&a, 0x22222222UL);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_CONN);
    StLocal(&b, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, 0);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_NDM);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.nDisc == 1 && a.lastCondition == IC_REMOTE_DISCONNECTION);

    /* an SNRM for someone else is kept but not answered */
    ConnReset(&a, &b);
    ConnectRequest(&a, 0x33333333UL);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_NDM);
    CHECK(b.nConnInd == 0);
    CHECK(b.st.IS_remoteSnrmFrame != NULL);
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void DataRequest(Node *n, const void *data, int len)
{
    StLocalData(n, (ILE_REQUEST << 8) | IRV_DATA, (unsigned) len, data, len);
}

/* the stations connected and talking: a primary, b secondary */
static void Connected(Node *a, Node *b)
{
    int tries;

    /* a connection address of 0xc0 (the address 0x60 with C/R clear) is read as
     * a BOF by the asm, a frame to it is lost: the asm has the flaw, take
     * another address */
    for (tries = 0; tries < 20; tries++) {
	IrlapCtl c;

	ConnReset(a, b);
	ConnectRequest(a, 0x22222222UL);
	memset(&c, 0, sizeof(c));
	c.op = IRC_ST_RUN;
	c.p[0] = &a->st;
	Call(&c);
	if ((a->st.IS_connAddr & ~IAF_CRBIT) != 0xc0) {
	    break;
	}
    }
    Pump(a, b);
    ConnectResponse(b);
    Pump(a, b);
    CHECK(a->st.IS_state == IMS_XMIT_P && b->st.IS_state == IMS_RECV_S);
}

static void TestTransfer(void)
{
    static Node a, b;
    unsigned char buf[64];
    int i, k;
    unsigned char want[4000];
    int wantLen = 0;

    Connected(&a, &b);
    /* the secondary answers the poll, the primary has the turn */
    Advance(&a, &b, 10);
    CHECK(a.st.IS_state == IMS_RECV_P || a.st.IS_state == IMS_XMIT_P);

    /* ten frames from the primary: Ns wraps around */
    for (i = 0; i < 10; i++) {
	for (k = 0; k < 20; k++) {
	    buf[k] = (unsigned char) (i * 20 + k);
	}
	DataRequest(&a, buf, 20);
	memcpy(want + wantLen, buf, 20);
	wantLen += 20;
	Advance(&a, &b, 40);
    }
    CHECK(b.nData == 10);
    CHECK(b.rxLen == wantLen && memcmp(b.rx, want, wantLen) == 0);

    /* and ten back */
    wantLen = 0;
    for (i = 0; i < 10; i++) {
	for (k = 0; k < 20; k++) {
	    buf[k] = (unsigned char) (200 - i * 7 - k);
	}
	DataRequest(&b, buf, 20);
	memcpy(want + wantLen, buf, 20);
	wantLen += 20;
	Advance(&a, &b, 40);
    }
    CHECK(a.nData == 10);
    CHECK(a.rxLen == wantLen && memcmp(a.rx, want, wantLen) == 0);
    CHECK(a.st.IS_pendingData == 0 && b.st.IS_pendingData == 0);

    /* a lost frame: the next poll finds the wrong Nr and the frame is resent */
    a.nData = b.nData = 0;
    b.rxLen = 0;
    memset(buf, 0x5a, 8);
    a.drop = 1;
    DataRequest(&a, buf, 8);
    Pump(&a, &b);
    a.drop = 0;
    Advance(&a, &b, 200);
    CHECK(b.nData == 1);
    CHECK(b.rxLen == 8 && b.rx[0] == 0x5a);

    /* a unit data frame in both directions */
    a.nUnit = b.nUnit = 0;
    StLocalData(&a, (ILE_REQUEST << 8) | IRV_UNIT_DATA, 4, "abcd", 4);
    Advance(&a, &b, 100);
    CHECK(b.nUnit == 1);

    /* the disconnection of the primary: disc, ua */
    StLocal(&a, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, 0);
    Advance(&a, &b, 100);
    CHECK(a.st.IS_state == IMS_NDM && b.st.IS_state == IMS_NDM);
    CHECK(b.nDisc == 1 && b.lastCondition == IC_REMOTE_DISCONNECTION);
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void Frame(Node *a, Node *b, Node *to, int addr, int ctrl,
		  const void *data, int len)
{
    StPost(to, IRC_ST_FRAME, addr, ctrl, len, (void *) data);
    Pump(a, b);
}

static void TestSecondary(void)
{
    static Node a, b;
    unsigned char last[1200];
    IrlapRxFrame fr;

    /* the primary resets the link: SNRM, the secondary asks its client */
    Connected(&a, &b);
    Advance(&a, &b, 10);
    CHECK(a.st.IS_state == IMS_XMIT_P);
    a.nReset = b.nReset = 0;
    StLocal(&a, (ILE_REQUEST << 8) | IRV_RESET, 0, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_RESET_P);
    CHECK(b.st.IS_state == IMS_RESET_CHECK_S);
    CHECK(b.nReset == 1);
    StLocal(&b, (ILE_RESPONSE << 8) | IRSV_RESET, 0, 0);
    Pump(&a, &b);
    Advance(&a, &b, 10);
    CHECK(a.nReset == 1);			/* the confirmation */
    CHECK(a.st.IS_state == IMS_XMIT_P && b.st.IS_state == IMS_RECV_S);
    CHECK(a.st.IS_vs == 0 && b.st.IS_vr == 0);

    /* the secondary is busy: RNR with the final bit, the primary waits */
    StLocal(&b, (ILE_LOCAL_BUSY << 8) | ILBV_DETECTED, 0, 0);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_BUSY_WAIT_S);
    Advance(&a, &b, 60);
    CHECK(b.st.IS_state == IMS_BUSY_WAIT_S);
    CHECK(a.st.IS_status & ISS_REMOTE_BUSY || a.st.IS_state == IMS_XMIT_P);
    StLocal(&b, (ILE_LOCAL_BUSY << 8) | ILBV_CLEARED, 0, 0);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_RECV_S);

    /* the FRMR waits in ERROR_S for the poll */
    b.st.IS_state = IMS_ERROR_S;
    b.st.IS_frmrFrame[0] = 0x55;
    b.st.IS_frmrFrame[1] = 0x66;
    b.st.IS_frmrFrame[2] = 0x01;
    nWire = 0;
    wireSent = 0;
    {
	IrlapCtl c;

	StPost(&b, IRC_ST_FRAME, a.st.IS_connAddr, 0x11, 0, NULL);	/* RR:P */
	memset(&c, 0, sizeof(c));
	c.op = IRC_ST_RUN;
	c.p[0] = &b.st;
	Call(&c);
    }
    CHECK(b.st.IS_state == IMS_RECV_S);
    CHECK(nWire >= 1);
    CHECK(DrvRead(&a.st, wire[0].bytes, wire[0].n, last, 1200, &fr) == 0);
    CHECK(fr.ctrl == 0x97 && fr.dataSize == 3);
    CHECK(last[0] == 0x55 && last[1] == 0x66 && last[2] == 0x01);

    /* a disconnect in SCLOSE and in ERROR_S */
    b.nDisc = 0;
    b.st.IS_state = IMS_SCLOSE;
    Frame(&a, &b, &b, a.st.IS_connAddr, 0x53, NULL, 0);
    CHECK(b.st.IS_state == IMS_NDM && b.nDisc == 1);
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void TestXchg(void)
{
    static Node a, b;
    unsigned char buf[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

    /* the secondary asks for the primary role and gets it */
    Connected(&a, &b);
    Advance(&a, &b, 10);
    a.st.IS_state = IMS_RECV_P;			/* a has polled */
    b.st.IS_state = IMS_XMIT_S;			/* and b has the turn */
    StLocal(&b, (ILE_LOCAL_BUSY << 8) | ILBV_SXCHG_REQ, 0, 0);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_RXWAIT_S);
    CHECK(a.st.IS_state == IMS_XCHG_P);
    StLocal(&a, (ILE_RESPONSE << 8) | IRSV_SXCHG, 0, 0);
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_RECV_S && !(a.st.IS_connAddr & 1));
    CHECK(b.st.IS_state == IMS_XMIT_P && (b.st.IS_connAddr & 1));

    /* the roles work: data from the new primary b to the new secondary a */
    DataRequest(&b, buf, 8);
    Advance(&a, &b, 100);
    CHECK(a.nData >= 1 && a.rxLen >= 8);

    /* denied: the secondary stays secondary */
    Connected(&a, &b);
    Advance(&a, &b, 10);
    a.st.IS_state = IMS_RECV_P;
    b.st.IS_state = IMS_XMIT_S;
    StLocal(&b, (ILE_LOCAL_BUSY << 8) | ILBV_SXCHG_REQ, 0, 0);
    Pump(&a, &b);
    StLocal(&a, (ILE_RESPONSE << 8) | IRSV_SXCHG, PXF_DENIED, 0);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_XMIT_S);
    CHECK(a.st.IS_state == IMS_RECV_P && (a.st.IS_connAddr & 1));
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void TestSniff(void)
{
    static Node a, b;
    unsigned char xid[35];

    memset(xid, 0, sizeof(xid));
    xid[0] = 0x22; xid[1] = xid[2] = xid[3] = 0x22;	/* the sniffer's address */
    /* a sniff response in NDM goes to the client with the sniff flag */
    ConnReset(&a, &b);
    StPost(&a, IRC_ST_FRAME, 0xfe, 0xbf, sizeof(xid), xid);
    Pump(&a, &b);
    CHECK(a.nDiscInd == 1 && (a.lastFlags & DLF_SNIFF));
    CHECK(a.st.IS_state == IMS_NDM);

    /* the client's connect request with ICF_SNIFF in NDM: ConnectRequestNDM
     * calls SniffConnectRequestNDM and the state is SCONN (the C code
     * returned without changing it); no SNRM is sent before the sniffer
     * answers */
    {
	IrlapQos q;

	ConnReset(&a, &b);
	memset(&q, 0, sizeof(q));
	q.QOS_flags = QOSF_DEFAULT_PARAMS;
	StLocalData(&a, (ILE_REQUEST << 8) | IRV_CONNECT, ICF_SNIFF, &q,
		    sizeof(q));
	Pump(&a, &b);
	CHECK(a.st.IS_state == IMS_SCONN);
    }

    /* connect to a sniffer: SCONN, the response, SNRM, UA from the sniffer */
    a.st.IS_state = IMS_SCONN;
    b.st.IS_state = IMS_SNIFF;
    StPost(&a, IRC_ST_FRAME, 0xfe, 0xbf, sizeof(xid), xid);
    Pump(&a, &b);
    CHECK(b.st.IS_state == IMS_RECV_S);
    CHECK(a.st.IS_state == IMS_XMIT_P);		/* the RR answer gave the turn back */
    CHECK(a.nConnConf == 1 && b.nConnConf == 1);
    CHECK((a.st.IS_connAddr & ~1) == b.st.IS_connAddr);

    /* the sniffer is not found: the failure after the P timer */
    ConnReset(&a, &b);
    a.st.IS_state = IMS_SCONN;
    StPost(&a, IRC_ST_FRAME, 0xfe, 0xbf, sizeof(xid), xid);
    a.drop = 1;
    Pump(&a, &b);
    CHECK(a.st.IS_state == IMS_SSETUP);
    a.drop = 0;
    Advance(&a, &b, 100);
    CHECK(a.st.IS_state == IMS_NDM && a.nDisc == 1 &&
	  a.lastCondition == IC_SNIFF_CONNECTION_FAILURE);
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

static void TestUnacked(void)
{
    static Node a, b;
    unsigned char buf[5] = { 0x77, 1, 2, 3, 4 };

    Connected(&a, &b);
    Advance(&a, &b, 10);
    /* the frame never arrives: when the link times out it is reported */
    a.drop = 1;
    DataRequest(&a, buf, 5);
    Advance(&a, &b, 3000);
    CHECK(a.st.IS_state == IMS_NDM);
    CHECK(a.nDisc == 1 && a.lastCondition == IC_CONNECTION_TIMEOUT_P);
    CHECK(a.nUnacked == 1 && a.unackedSize == 5 && a.unackedFirst == 0x77);
    StPost(&a, IRC_ST_FREE, 0, 0, 0, NULL);
    StPost(&b, IRC_ST_FREE, 0, 0, 0, NULL);
}

/* ---- two stations over a pseudo terminal: A on the serial driver, B on the
 * master side of the pty (no hardware) ---- */

static int ptySlave, ptyMaster, hostRead, hostWritten, serWrites, serBytes;
static int (*serWriteOrig)(void *ctx, const byte *buf, word len);
static int CountWrite(void *ctx, const byte *buf, word len)
{
    serWrites++;
    serBytes += len;
    return serWriteOrig(ctx, buf, len);
}

static int HostWrite(void *ctx, const byte *buf, word len)
{
    word at = 0;
    int spins = 0;

    (void) ctx;
    while (at < len && spins < 100000) {
	ssize_t n = write(ptyMaster, buf + at, len - at);

	if (n > 0) {
	    at = (word) (at + n);
	    hostWritten += (int) n;
	} else {
	    spins++;
	}
    }
    return at == len ? 0 : -1;
}

static int HostRead(void *ctx, byte *buf, word max)
{
    ssize_t n = read(ptyMaster, buf, max);

    (void) ctx;
    if (n > 0) {
	hostRead += (int) n;
    }
    return n > 0 ? (int) n : 0;
}

static IrlapStation *PortStation(void *port)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_STATION;
    c.p[0] = port;
    Call(&c);
    return c.p[3];
}

static void PortTickBoth(void *pa, void *pb)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_TICK;
    c.p[0] = pa;
    Call(&c);
    c.p[0] = pb;
    Call(&c);
}

#define SERWAIT(cond) \
    do { int n_; for (n_ = 0; n_ < 1500 && !(cond); n_++) { \
	PortTickBoth(pa, pb); TimerSleep(1); } } while (0)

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

static void TestSerial(void)
{
    static Node a, b;
    IrlapLine la, lb;
    IrlapCtl c;
    void *pa, *pb;
    IrlapStation *sa, *sb;
    IrlapQos q;
    unsigned char msg[40];
    int i;

    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&la, 0, sizeof(la));
    memset(&lb, 0, sizeof(lb));
    memset(&c, 0, sizeof(c));
    c.op = IRC_SERIAL_OPEN;
    c.p[0] = &la;
    c.n[0] = 0;				/* COM1 */
    c.n[1] = IRLAP_SB_115200;
    Call(&c);
    CHECK(c.n[2] != 0);
    if (!c.n[2]) {
	return;
    }
    serWriteOrig = la.write;
    la.write = CountWrite;
    lb.write = HostWrite;
    lb.read = HostRead;
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_CREATE;
    c.p[0] = &la;
    c.p[1] = (void *) EnvIndicate;
    c.p[2] = &a;
    c.n[0] = 0x11111111UL;
    Call(&c);
    pa = c.p[3];
    c.p[0] = &lb;
    c.p[2] = &b;
    c.n[0] = 0x22222222UL;
    Call(&c);
    pb = c.p[3];
    CHECK(pa && pb);
    /* the serial driver set the line: raw again (no XON/XOFF, the frames have any byte) */
    {
	struct termios t2;

	tcgetattr(ptySlave, &t2);
	cfmakeraw(&t2);
	tcsetattr(ptySlave, TCSANOW, &t2);
    }
    sa = PortStation(pa);
    sb = PortStation(pb);

    /* discovery over the line */
    StationPost(sa, (ILE_REQUEST << 8) | IRV_DISCOVERY, 0, NULL, 0);
    SERWAIT(a.nDiscConf >= 1);
    CHECK(a.nDiscConf == 1 && a.confEntries == 1);

    /* connect, data both ways, disconnect */
    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = 0x22222222UL;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sa, (ILE_REQUEST << 8) | IRV_CONNECT, 0, &q, sizeof(q));
    SERWAIT(b.nConnInd >= 1);
    CHECK(b.nConnInd == 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    SERWAIT(a.nConnConf >= 1);
    CHECK(a.nConnConf == 1);
    for (i = 0; i < 40; i++) {
	msg[i] = (unsigned char) (i * 3 + 1);
    }
    StationPost(sa, (ILE_REQUEST << 8) | IRV_DATA, 40, msg, 40);
    SERWAIT(b.rxLen >= 40);
    CHECK(b.rxLen == 40 && memcmp(b.rx, msg, 40) == 0);
    StationPost(sb, (ILE_REQUEST << 8) | IRV_DATA, 40, msg, 40);
    SERWAIT(a.rxLen >= 40);
    CHECK(a.rxLen == 40 && memcmp(a.rx, msg, 40) == 0);
    StationPost(sa, (ILE_REQUEST << 8) | IRV_DISCONNECT, 0, NULL, 0);
    SERWAIT(b.nDisc >= 1);
    CHECK(b.nDisc == 1 && b.lastCondition == IC_REMOTE_DISCONNECTION);

    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pa;
    Call(&c);
    c.p[0] = pb;
    Call(&c);
    memset(&c, 0, sizeof(c));
    c.op = IRC_SERIAL_CLOSE;
    c.p[0] = &la;
    Call(&c);
}

/* ---- the native interface: a client registers with the driver and has a
 * station on COM1 (the pty), the peer is a station on the master side ---- */

static void NativeCb(void *ctx, word client, const IrlapIndication *ind)
{
    (void) client;
    EnvIndicate(ctx, ind);
}

#define NWAIT(cond) \
    do { int n_; for (n_ = 0; n_ < 1500 && !(cond); n_++) { \
	IrlapCtl c_; memset(&c_, 0, sizeof(c_)); c_.op = IRC_PORT_TICK; \
	c_.p[0] = pb; Call(&c_); TimerSleep(1); } } while (0)

static Boolean Nir(unsigned fn, DriverRegs *r)
{
    return irlap((word) fn, r);
}

static void TestNative(void)
{
    static Node a, b;
    IrlapLine lb;
    IrlapCtl c;
    void *pb;
    IrlapStation *sb;
    DriverRegs r;
    unsigned char info[23], msg[30];
    IrlapQos q;
    unsigned client;
    int i;

    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&lb, 0, sizeof(lb));
    memset(info, 0x5a, sizeof(info));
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

    memset(&r, 0, sizeof(r));
    r.DR_ax = 0;
    r.DR_farPtr = (void *) NativeCb;
    r.DR_esDi = &a;
    r.DR_dsSi = info;
    CHECK(!Nir(NIR_REGISTER_NATIVE_CLIENT, &r));
    client = (unsigned) r.DR_bx;
    CHECK(client == 1);

    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    r.DR_cx = 0;
    CHECK(!Nir(NIR_DISCOVERY_REQUEST, &r));
    NWAIT(a.nDiscConf >= 1);
    CHECK(a.nDiscConf == 1 && a.confEntries == 1);

    memset(&q, 0, sizeof(q));
    q.QOS_devAddr = 0x22222222UL;
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    r.DR_dsSi = &q;
    CHECK(!Nir(NIR_CONNECT_REQUEST, &r));
    NWAIT(b.nConnInd >= 1);
    CHECK(b.nConnInd == 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    NWAIT(a.nConnConf >= 1);
    CHECK(a.nConnConf == 1);

    for (i = 0; i < 30; i++) {
	msg[i] = (unsigned char) (0x40 + i);
    }
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    r.DR_cx = 30;
    r.DR_dsSi = msg;
    CHECK(!Nir(NIR_DATA_REQUEST, &r));
    NWAIT(b.rxLen >= 30);
    CHECK(b.rxLen == 30 && memcmp(b.rx, msg, 30) == 0);
    /* too big, too small */
    r.DR_cx = 0;
    CHECK(Nir(NIR_DATA_REQUEST, &r) && r.DR_di == IE_DATA_FRAME_TOO_SMALL);
    r.DR_cx = 4000;
    CHECK(Nir(NIR_DATA_REQUEST, &r) && r.DR_di == IE_DATA_FRAME_TOO_BIG);

    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    CHECK(!Nir(NIR_DISCONNECT_REQUEST, &r));
    NWAIT(b.nDisc >= 1);
    CHECK(b.nDisc == 1 && b.lastCondition == IC_REMOTE_DISCONNECTION);
    NWAIT(a.nDisc >= 1);
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    CHECK(!Nir(NIR_UNREGISTER, &r));
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pb;
    Call(&c);
}

/* ---- the socket interface: a socket client (the fake library) registers
 * with the driver on COM1 (the pty), connects to the station on the master
 * side by its name, sends a packet in fragments, gets one and disconnects ---- */

static struct {
    int linkOpened, linkClosed, packets, size, flags, lport, rport;
    unsigned char data[1000];
    unsigned domain;
} lib;

static Boolean LibStrategy(word op, DriverRegs *r)
{
    switch (op) {
    case SCO_LINK_OPENED:
	lib.linkOpened++;
	break;
    case SCO_LINK_CLOSED:
	lib.linkClosed++;
	break;
    case SCO_RECEIVE_PACKET: {
	IrlapCtl c;

	memset(&c, 0, sizeof(c));
	c.op = IRC_HUGE_TAKE;
	c.n[0] = r->DR_cx;
	c.n[1] = r->DR_dx;
	c.p[0] = lib.data;
	Call(&c);
	lib.size = (int) c.n[2];
	lib.flags = (int) c.n[3];
	lib.lport = (int) c.n[4];
	lib.rport = (int) c.n[5];
	lib.packets++;
	break;
    }
    }
    return FALSE;
}

static volatile int connDone, connFail;
static word connAx;
static unsigned connClient;

static word ConnectThread(word arg)
{
    DriverRegs r;
    static const char addr[] = "GEOSB";

    (void) arg;
    memset(&r, 0, sizeof(r));
    r.DR_bx = connClient;
    r.DR_cx = 60 * 30;
    r.DR_ax = 5;
    r.DR_dsSi = (void *) addr;
    connFail = irlap(DR_SOCKET_LINK_CONNECT_REQUEST, &r);
    connAx = (word) r.DR_ax;
    connDone = 1;
    return 0;
}

static void PostSeq(IrlapStation *st, unsigned code, unsigned cx, unsigned long seq,
		    const void *data, int len)
{
    IrlapCtl c;

    memset(&c, 0, sizeof(c));
    c.op = IRC_ST_LOCAL_DATA;
    c.p[0] = st;
    c.n[0] = code;
    c.n[1] = cx;
    c.n[2] = seq;
    c.p[1] = (void *) data;
    c.n[3] = len;
    Call(&c);
}

static void TestSocket(void)
{
    static Node b;
    IrlapLine lb;
    IrlapCtl c;
    void *pb;
    IrlapStation *sb;
    DriverRegs r;
    IrlapQos q;
    unsigned client;
    unsigned char msg[300];
    int i;
    unsigned long huge;
    unsigned long han, chunk;

    memset(&b, 0, sizeof(b));
    memset(&lb, 0, sizeof(lb));
    lb.write = HostWrite;
    lb.read = HostRead;
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_CREATE;
    c.p[0] = &lb;
    c.p[1] = (void *) EnvIndicate;
    c.p[2] = &b;
    c.n[0] = 0x33333333UL;
    Call(&c);
    pb = c.p[3];
    sb = PortStation(pb);
    strcpy((char *) sb->IS_discoveryXIDFrame.IDXF_discoveryInfo, "GEOSB");
    sb->IS_status |= ISS_SOCKET_CLIENT;

    memset(&r, 0, sizeof(r));
    r.DR_bx = 77;
    r.DR_farPtr = (void *) LibStrategy;
    r.DR_dsSi = (void *) "IRLAP";
    CHECK(!irlap(DR_SOCKET_REGISTER, &r));
    client = (unsigned) r.DR_bx;
    CHECK(client != 0 && (r.DR_cx >> 8) == sizeof(SequencedHeader));

    connClient = client;
    connDone = 0;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ConnectThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    NWAIT(b.nConnInd >= 1);
    CHECK(b.nConnInd == 1);
    memset(&q, 0, sizeof(q));
    q.QOS_flags = QOSF_DEFAULT_PARAMS;
    StationPost(sb, (ILE_RESPONSE << 8) | IRSV_CONNECT, 0, &q, sizeof(q));
    NWAIT(connDone);
    CHECK(connDone && !connFail && connAx == client);
    CHECK(b.nDiscInd >= 1);

    /* a packet of 300 bytes goes in fragments */
    for (i = 0; i < 300; i++) {
	msg[i] = (unsigned char) (i * 7);
    }
    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_CREATE;
    Call(&c);
    huge = c.n[0];
    CHECK(huge != 0);
    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_PACKET;
    c.n[0] = huge;
    c.p[0] = msg;
    c.n[1] = 300;
    Call(&c);
    han = c.n[2];
    chunk = c.n[3];
    CHECK(han != 0);
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    r.DR_dx = han;
    r.DR_bp = chunk;
    r.DR_cx = 300;
    CHECK(!irlap(DR_SOCKET_SEND_DATA, &r));
    NWAIT(b.rxLen >= 300 + 2 * ((300 + 63) / 64));
    {
	/* the frames: seqInfo (the bytes left) and up to maxIFrameSize bytes */
	int at = 0, got = 0, left = 300;
	Boolean ok = TRUE;

	while (got < 300 && at + 2 <= b.rxLen) {
	    int seq = b.rx[at] | (b.rx[at + 1] << 8);
	    int n = left > (int) sb->IS_maxIFrameSizeIn ? (int) sb->IS_maxIFrameSizeIn : left;

	    if (seq != left || at + 2 + n > b.rxLen ||
		memcmp(b.rx + at + 2, msg + got, n) != 0) {
		ok = FALSE;
		break;
	    }
	    at += 2 + n;
	    got += n;
	    left -= n;
	}
	CHECK(ok && got == 300);
    }
    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_DESTROY;
    c.n[0] = huge;
    Call(&c);

    /* a packet from the peer, in fragments of 60, 60 and 30 (the data size is 64) */
    PostSeq(sb, (ILE_REQUEST << 8) | IRV_DATA, 60, 150, msg, 60);
    PostSeq(sb, (ILE_REQUEST << 8) | IRV_DATA, 60, 90, msg + 60, 60);
    PostSeq(sb, (ILE_REQUEST << 8) | IRV_DATA, 30, 30, msg + 120, 30);
    NWAIT(lib.packets >= 1);
    printf("DBG packets %d pend %d state %d connAddr %x\n", lib.packets, sb->IS_pendingData, sb->IS_state, sb->IS_connAddr);
    CHECK(lib.packets == 1 && lib.size == 150 && memcmp(lib.data, msg, 150) == 0);

    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    CHECK(!irlap(DR_SOCKET_DISCONNECT_REQUEST, &r));
    NWAIT(b.nDisc >= 1);
    CHECK(b.nDisc == 1);
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    CHECK(!irlap(DR_SOCKET_UNREGISTER, &r));
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pb;
    Call(&c);
}

/* ---- datagrams: A (the socket client, address UNKNOWN) sends one to the
 * station GEOSB and gets one from it ---- */

static volatile int dgDone, dgFail;
static unsigned dgClient;
static unsigned long dgHan, dgChunk;

static word DgThread(word arg)
{
    DriverRegs r;

    (void) arg;
    memset(&r, 0, sizeof(r));
    r.DR_bx = dgClient;
    r.DR_dx = dgHan;
    r.DR_bp = dgChunk;
    dgFail = irlap(DR_SOCKET_SEND_DATAGRAM, &r);
    dgDone = 1;
    return 0;
}

static void TestDatagram(void)
{
    static Node b;
    IrlapLine lb;
    IrlapCtl c;
    void *pb;
    IrlapStation *sb;
    DriverRegs r;
    unsigned client;
    unsigned char pay[20], frame[64];
    unsigned long huge;
    int i;

    for (i = 0; i < 20; i++) {
	pay[i] = (unsigned char) (0x80 + i);
    }
    lib.packets = 0;
    memset(&b, 0, sizeof(b));
    memset(&lb, 0, sizeof(lb));
    lb.write = HostWrite;
    lb.read = HostRead;
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_CREATE;
    c.p[0] = &lb;
    c.p[1] = (void *) EnvIndicate;
    c.p[2] = &b;
    c.n[0] = 0x44444444UL;
    Call(&c);
    pb = c.p[3];
    sb = PortStation(pb);
    strcpy((char *) sb->IS_discoveryXIDFrame.IDXF_discoveryInfo, "GEOSB");
    sb->IS_status |= ISS_SOCKET_CLIENT;

    memset(&r, 0, sizeof(r));
    r.DR_bx = 77;
    r.DR_farPtr = (void *) LibStrategy;
    r.DR_dsSi = (void *) "IRLAP";
    CHECK(!irlap(DR_SOCKET_REGISTER, &r));
    client = (unsigned) r.DR_bx;
    CHECK((r.DR_cx & 0xff) == 14 + 28);

    /* the datagram packet: DatagramHeader (14 bytes), the address, the data */
    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_CREATE;
    Call(&c);
    huge = c.n[0];
    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_DGRAM;
    c.n[0] = huge;
    c.p[0] = pay;
    c.n[1] = 20;
    c.p[1] = (void *) "GEOSB";
    c.n[4] = 0x1234;		/* local port */
    c.n[5] = 0x5678;		/* remote port */
    Call(&c);
    dgHan = c.n[2];
    dgChunk = c.n[3];
    CHECK(dgHan != 0);
    dgClient = client;
    dgDone = 0;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, DgThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    NWAIT(dgDone && b.nUnit >= 1);
    CHECK(dgDone && !dgFail);
    CHECK(b.nUnit >= 1);
    /* UI frame: seqInfo, the info (28 bytes) and the data */
    CHECK(b.rxLen == 2 + 28 + 20);
    CHECK(b.rx[2] == 0x64 && b.rx[3] == 0x69 && b.rx[4] == 0x67 && b.rx[5] == 0x73);
    CHECK(memcmp(b.rx + 2 + 28, pay, 20) == 0);
    CHECK(b.rx[2 + 28 - 16] == 'G');		/* the address in the info */
    CHECK((b.rx[2 + 8] | (b.rx[2 + 9] << 8)) == 0x5678);	/* ports crossed */

    /* a datagram to us: info with the address UNKNOWN */
    memset(frame, 0, sizeof(frame));
    frame[0] = 0x64; frame[1] = 0x69; frame[2] = 0x67; frame[3] = 0x73;
    frame[4] = 28; frame[5] = 0;		/* data offset */
    frame[6] = 7;				/* address size */
    frame[7] = 12;				/* address offset */
    frame[8] = 0x11; frame[9] = 0x22;		/* local port */
    frame[10] = 0x33; frame[11] = 0x44;		/* remote port */
    memcpy(frame + 12, "UNKNOWN", 7);
    memcpy(frame + 28, pay, 20);
    PostSeq(sb, (ILE_REQUEST << 8) | IRV_UNIT_DATA, 48, 48, frame, 48);
    NWAIT(lib.packets >= 1);
    CHECK(lib.packets == 1);
    CHECK(lib.size == 20 && memcmp(lib.data, pay, 20) == 0);
    CHECK(lib.flags == 1 && lib.lport == 0x2211 && lib.rport == 0x4433);

    memset(&c, 0, sizeof(c));
    c.op = IRC_HUGE_DESTROY;
    c.n[0] = huge;
    Call(&c);
    memset(&r, 0, sizeof(r));
    r.DR_bx = client;
    CHECK(!irlap(DR_SOCKET_UNREGISTER, &r));
    memset(&c, 0, sizeof(c));
    c.op = IRC_PORT_DESTROY;
    c.p[0] = pb;
    Call(&c);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    char ptyName[128];
    int slave;
    struct termios t;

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
    strcat(top, "IRLTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/SOCKET/irlap.geo", irlap_geode, irlap_geode_size);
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
    {
	GeodeHandle ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);

	CHECK(ansic != 0);
	HandleModifyOwner(KernelThisThread(), ansic);
    }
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
    FileSetStandardPath(SP_TOP);

    TestFcs();
    TestFrames();
    TestRead();
    TestRandom();
    TestTables();
    TestEvents();
    TestNegotiate();
    TestDiscovery();
    TestConnect();
    TestTransfer();
    TestSecondary();
    TestXchg();
    TestSniff();
    TestUnacked();
    TestSerial();
    TestNative();
    TestSocket();
    TestDatagram();

    if (fails) {
	printf("%d FAILED\n", fails);
	return 1;
    }
    printf("irlap: ok\n");
    return 0;
}
