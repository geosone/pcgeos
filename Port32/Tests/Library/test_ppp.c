/*
 * test_ppp.c -- the PPP protocol core (Driver/Socket/PPP: fsm, lcp, ipcp,
 * pap, chap, md5 and the frame layer of ppp.goc) against a software peer in
 * memory.  The driver is loaded as a geode and driven through the control
 * hook of its strategy (pppGlue.h); the glue hands the frames to this test,
 * which is the peer: it unframes them (async HDLC, escapes, FCS), answers
 * LCP (Configure, Terminate, Echo), authenticates the client with PAP or
 * CHAP (MD5) and assigns an address with IPCP, and feeds its frames back in
 * small pieces.  No serial driver, no modem.
 *
 *   pap      LCP up, PAP, IPCP gives 10.0.0.2, a datagram each way, close
 *   chap     the same with CHAP
 *   mschap   and with MS-CHAP (MD4 and DES of the driver; known answers)
 *   badpass  PAP refused: the link never opens and is reported closed
 *   resend   the first Configure-Request is lost: it is sent again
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

extern const unsigned char netutils_geode[], ppp_geode[], accpnt_geode[],
    ansic_geode[], math_geode[], ui_geode[], config_geode[], color_geode[];
extern const unsigned long netutils_geode_size, ppp_geode_size,
    accpnt_geode_size, ansic_geode_size, math_geode_size, ui_geode_size,
    config_geode_size, color_geode_size;

/* Driver/Socket/PPP/pppGlue.h, the part a client of the hook needs */
typedef struct {
    void (*write)(void *ctx, const byte *data, word len);
    void (*closeDevice)(void *ctx);
    void (*linkOpened)(void *ctx);
    void (*linkClosed)(void *ctx, int error);
    void (*deliver)(void *ctx, const byte *data, word len);
    void *ctx;
    void (*deliverPacket)(void *ctx, optr buffer, word size);
} PppGlueOps;
typedef struct {
    const char *user;
    const char *secret;
} PppTestUser;
#define PPP_CONTROL	0x100
enum { PC_ATTACH, PC_USER, PC_OPEN, PC_CLOSE, PC_INPUT, PC_TICK, PC_STATE,
       PC_DETACH, PC_SEND };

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

#include "ppppeer.h"

static int closes, opens, linksClosed, lastErr, delivered;
static unsigned char deliveredData[200];

static void GlueWrite(void *ctx, const byte *data, word len)
{
    (void) ctx;
    PeerFeed(data, len);
}

static void GlueClose(void *ctx) { (void) ctx; closes++; }
static void GlueOpened(void *ctx) { (void) ctx; opens++; }
static void GlueClosed(void *ctx, int err)
{
    (void) ctx;
    linksClosed++;
    lastErr = err;
}
static void GlueDeliver(void *ctx, const byte *d, word n)
{
    (void) ctx;
    delivered++;
    memcpy(deliveredData, d, n < sizeof(deliveredData) ? n : sizeof(deliveredData));
}

static DriverStrategy *ppp;

static void Ctl(word cmd, void *p, word cx, DriverRegs *out)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = cmd;
    r.DR_cx = cx;
    r.DR_farPtr = p;
    ppp(PPP_CONTROL, &r);
    if (out)
	*out = r;
}

/* bring the peer's frames to the client in small pieces, until quiet */
static void Pump(void)
{
    int rounds;

    for (rounds = 0; rounds < 200 && P.outLen; rounds++) {
	unsigned char buf[8192];
	int n = P.outLen, at;

	memcpy(buf, P.out, n);
	P.outLen = 0;
	for (at = 0; at < n; at += 5)
	    Ctl(PC_INPUT, buf + at, (word) (n - at < 5 ? n - at : 5), NULL);
    }
}

static PppGlueOps gops = { GlueWrite, GlueClose, GlueOpened, GlueClosed,
			   GlueDeliver, NULL, NULL };

static int msChapFlag;

static void Start(int auth, const char *peerSecret, int dropFirst)
{
    PppTestUser u = { "alice", "wonderland" };

    memset(&P, 0, sizeof(P));
    P.auth = auth;
    P.user = "alice";
    P.secret = peerSecret;
    P.dropFirst = dropFirst;
    P.msChap = msChapFlag;
    opens = closes = linksClosed = lastErr = delivered = 0;
    Ctl(PC_ATTACH, &gops, 0, NULL);
    Ctl(PC_USER, &u, 0, NULL);
    Ctl(PC_OPEN, NULL, 0, NULL);
}

static void State(unsigned *lcp, unsigned *ipcp, unsigned long *our,
		  unsigned long *her, unsigned *auth)
{
    DriverRegs r;

    Ctl(PC_STATE, NULL, 0, &r);
    *lcp = r.DR_ax;
    *ipcp = r.DR_bx;
    *our = ((unsigned long) r.DR_dx << 16) | (word) r.DR_cx;
    *her = ((unsigned long) r.DR_di << 16) | (word) r.DR_si;
    *auth = r.DR_bp;
}

#define OPENED 9

static void Datagrams(void)
{
    unsigned char dg[40], back[40];
    int i;

    /* from the peer: an IP header (UDP) with a payload */
    memset(dg, 0, sizeof(dg));
    dg[0] = 0x45; dg[2] = 0; dg[3] = 32; dg[8] = 64; dg[9] = 17;
    dg[12] = 10; dg[15] = 1; dg[16] = 10; dg[19] = 2;
    for (i = 20; i < 32; i++)
	dg[i] = (unsigned char) (i * 3);
    SendFrame(PROTO_IP, dg, 32);
    Pump();
    CHECK(delivered == 1);
    CHECK(!memcmp(deliveredData, dg, 32));
    /* from the client */
    memcpy(back, dg, 32);
    back[12] = 10; back[15] = 2; back[16] = 10; back[19] = 1;
    {
	DriverRegs r;

	Ctl(PC_SEND, back, 32, &r);
	CHECK(r.DR_ax == 1);
    }
    CHECK(P.ipSeen == 1 && P.ipLen == 32 && !memcmp(P.ip, back, 32));
}

static void Session(const char *name, int auth, const char *peerSecret,
		    int dropFirst, int expectUp)
{
    unsigned lcp, ipcp, au, t;
    unsigned long our, her;

    printf("== %s\n", name);
    Start(auth, peerSecret, dropFirst);
    for (t = 0; t < 40; t++) {
	Pump();
	State(&lcp, &ipcp, &our, &her, &au);
	if (expectUp ? opens : linksClosed)
	    break;
	Ctl(PC_TICK, NULL, 0, NULL);
    }
    Pump();
    State(&lcp, &ipcp, &our, &her, &au);
    printf("   lcp %u ipcp %u our %lx her %lx auth %u opened %d closed %d "
	   "ticks %u\n", lcp, ipcp, our, her, au, opens, linksClosed, t);
    CHECK(P.badFrames == 0);
    if (expectUp) {
	CHECK(lcp == OPENED && ipcp == OPENED);
	CHECK(our == 0x0a000002UL && her == 0x0a000001UL);
	CHECK(au == (auth == PROTO_PAP ? 1u : auth == PROTO_CHAP ? 2u : 0u));
	CHECK(opens == 1 && linksClosed == 0);
	if (dropFirst)
	    CHECK(P.lcpReqs >= 2 && t > 0);
	Datagrams();
	Ctl(PC_CLOSE, NULL, 0, NULL);
	Pump();
	CHECK(P.termReq >= 1);
	CHECK(closes == 1 && linksClosed == 1);
    } else {
	CHECK(opens == 0);
	CHECK(linksClosed == 1);
	CHECK(closes == 1);
	CHECK(lastErr != 0);
    }
    Ctl(PC_DETACH, NULL, 0, NULL);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle ansic, drv;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    trace = getenv("PPP_TRACE") != NULL;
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
    strcat(top, "PPPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/ppp.geo", ppp_geode, ppp_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    {
	GeodeHandle cf = GeodeUseLibrary("config.geo", 0, 0, &e);

	CHECK(cf != 0);
    }
    FilePushDir();
    CHECK(FileSetCurrentPath(SP_SYSTEM, "socket") != 0);
    drv = GeodeUseDriver("ppp.geo", SOCKET_PROTO_MAJOR, SOCKET_PROTO_MINOR, &e);
    FilePopDir();
    CHECK(drv != 0);
    if (!drv) {
	printf("ppp.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    ppp = DriverStrategyOf(GeodeInfoDriver(drv));
    FileSetStandardPath(SP_TOP);
    {
	unsigned char h[16];
	static const unsigned char abc[16] = { 0x90, 0x01, 0x50, 0x98, 0x3c, 0xd2,
	    0x4f, 0xb0, 0xd6, 0x96, 0x3f, 0x7d, 0x28, 0xe1, 0x7f, 0x72 };

	Md5((const unsigned char *) "abc", 3, h);
	CHECK(!memcmp(h, abc, 16));
    }
    Session("pap", PROTO_PAP, "wonderland", 0, 1);
    Session("chap", PROTO_CHAP, "wonderland", 0, 1);
    msChapFlag = 1;
    Session("mschap", PROTO_CHAP, "wonderland", 0, 1);
    msChapFlag = 0;
    {
	/* MD4 and DES (md4.c, des.c: the driver's own) known answers */
	MD4_CTX c;
	unsigned char d[16], o[8];
	des_key_schedule ks;
	des_cblock key = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef };
	static const unsigned char abc4[16] = { 0xa4, 0x48, 0x01, 0x7a, 0xaf, 0x21,
	    0xd8, 0x52, 0x5f, 0xc1, 0x0a, 0xe8, 0x7a, 0xa6, 0x72, 0x9d };
	static const unsigned char des1[8] = { 0x3f, 0xa4, 0x0e, 0x8a, 0x98, 0x4d,
	    0x48, 0x15 };
	unsigned char nt[24], pw[21];

	MD4Init(&c);
	MD4Update(&c, (unsigned char *) "abc", 24);
	MD4Final(d, &c);
	CHECK(!memcmp(d, abc4, 16));
	des_set_key(&key, ks);
	des_ecb_encrypt((des_cblock *) "Now is t", (des_cblock *) o, ks,
			DES_ENCRYPT);
	CHECK(!memcmp(o, des1, 8));
	(void) nt;
	(void) pw;
    }
    Session("badpass", PROTO_PAP, "other", 0, 0);
    Session("resend", PROTO_PAP, "wonderland", 1, 1);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
