/*
 * test_gopher.c -- the Gopher library (Library/Gopher): a GopherSocketClass
 * object (Tests/Geode/gophtest) listens on the socket library as the
 * library's clients do; this test connects to it over the TCP/IP driver's
 * loopback as a gopher server (this library is the side that listens) and
 * sends a directory listing: three items, two of them typed lines the
 * parser must split into name, selector, host and port.  The geode copies
 * the menu items the parser made into its state, which the test checks.
 */
#define _GNU_SOURCE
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char socket_geode[], netutils_geode[], tcpip_geode[],
    resolver_geode[], accpnt_geode[], ansic_geode[], math_geode[],
    ui_geode[], config_geode[], color_geode[], lnkdrv_geode[],
    gopher_geode[], gophtest_geode[], streamc_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, lnkdrv_geode_size, gopher_geode_size,
    gophtest_geode_size, streamc_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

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

/* SocketAddress (CInclude/socket.goh), the address follows it */
typedef struct {
    word	port, manuf;
    word	domainSize;
    char	*domain;
    word	addressSize;
} SAddr;

/* an address with room for the bytes that follow */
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
#define SDT_SEQ_PACKET	1
#define SDT_STREAM	2
#define SSF_ADDRESS	0x8000
#define SRF_ADDRESS	0x8000
#define NO_TIMEOUT	(-1)

enum { SE_NORMAL = 0, SE_CONNECTION_REFUSED = 9, SE_CONNECTION_CLOSED = 11,
       SE_TIMED_OUT = 13, SE_UNKNOWN_DOMAIN = 15,
       SE_INFO_NOT_AVAILABLE = 21 };

typedef struct { word port, manuf; } SPort;
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
typedef int ConnectFn(word, SAddr *, int);
typedef int ListenFn(word, int);
typedef unsigned short AcceptFn(word, int);
typedef int SizeFn(const char *);
typedef void *CtrlFn(const char *);
typedef int ResFn(const char *, const void *, int, void *, int);
typedef word ArrayFn(unsigned long long);
typedef int OpenFn(SAddr *, int);
#define F(type, n)	((type *) fn[n])

#define MANUF_16BIT	12		/* MANUFACTURER_ID_SOCKET_16BIT_PORT */

static SPort Port(word n)
{
    SPort p;

    p.port = n;
    p.manuf = MANUF_16BIT;
    return p;
}


/* the address of a host on the loopback link: the link address (size 0)
 * and the four bytes of the IP address */
static void HostAddr(FullAddr *a, const char *host, word port)
{
    unsigned v[4] = { 0, 0, 0, 0 };

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[2] = v[0];
    a->bytes[3] = v[1];
    a->bytes[4] = v[2];
    a->bytes[5] = v[3];
    a->a.addressSize = 6;
}

/* the geode's state (Tests/Geode/gophtest.goc) */
#define GT_MAX_ITEMS 4
typedef struct {
    word	GTS_attached, GTS_done;
    word	GTS_count;
    word	GTS_type[GT_MAX_ITEMS], GTS_port[GT_MAX_ITEMS];
    char	GTS_name[GT_MAX_ITEMS][32], GTS_selector[GT_MAX_ITEMS][32],
		GTS_host[GT_MAX_ITEMS][32];
    word	GTS_cacheFiles;
    char	GTS_cacheName[40];
    word	GTS_langOk;
    word	GTS_utilOk;

} GtState;

static volatile int srvDone, srvConnect;
static const char listing[] =
    "1Documents\t/docs\tgopher.test.net\t70\n"
    "0Read me\t/readme.txt\tgopher.test.net\t7070\n"
    "1Games\t\tother.host.org\t70\n"
    ".\n";

/* the gopher server of the test: connects to the library's listener
 * (port 3), sends a directory and keeps the connection until the end */
static word ServerThread(word arg)
{
    word c;
    FullAddr a;
    int i, e = -1;

    (void) arg;
    HostAddr(&a, "127.0.0.1", 3);
    for (i = 0; i < 60 && e != 0; i++) {
	c = F(CreateFn, E_CREATE)(SDT_STREAM);
	e = F(ConnectFn, E_CONNECT)(c, &a.a, 1000);
	srvConnect = e;
	if (e) {
	    F(CloseFn, E_CLOSE)(c);
	    TimerSleep(30);
	}
    }
    if (e == 0) {
	F(SendFn, E_SEND)(c, listing, strlen(listing), 0, NULL);
	while (!srvDone)
	    TimerSleep(10);
	F(CloseFn, E_CLOSE)(c);
    }
    srvDone = 2;
    return 0;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, app;
    GtState *st;
    int i, w;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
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
    strcat(top, "GOPHERTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/color.geo", color_geode, color_geode_size);
    Put("SYSTEM/gopher.geo", gopher_geode, gopher_geode_size);
    Put("SYSTEM/streamc.geo", streamc_geode, streamc_geode_size);
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
    Put("SYSTEM/gophtest.geo", gophtest_geode, gophtest_geode_size);
    {
	char ini[300];

	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteStringSection("socket", "domains", "tcpip");
    InitFileWriteInteger("socket", "driverCloseDelay", 1);
    InitFileWriteString("tcpip", "driver", "tcpip.geo");
    InitFileWriteInteger("tcpip", "driverType", 0);
    InitFileWriteString("tcpip", "link", "lnkdrv.geo");
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    CHECK(GeodeUseLibrary("config.geo", 0, 0, &e) != 0);
    lib = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("socket.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    CHECK(fn[E_REGISTER] && fn[E_CREATE] && fn[E_RECV]);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    TimerSleep(60);
    app = GeodeLoad("gophtest.geo", GA_PROCESS, 0, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("gophtest.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    for (w = 0; w < 150 && !st->GTS_done; w++)
	TimerSleep(10);
    srvDone = 1;
    printf("done %u, connect %d, items %u, cache '%s'\n", st->GTS_done,
	   srvConnect, st->GTS_count, st->GTS_cacheName);
    for (i = 0; i < GT_MAX_ITEMS && i < st->GTS_count; i++)
	printf("item %d: type %u '%s' sel '%s' host '%s' port %u\n", i,
	       st->GTS_type[i], st->GTS_name[i], st->GTS_selector[i],
	       st->GTS_host[i], st->GTS_port[i]);
    CHECK(st->GTS_done && srvConnect == 0);
    CHECK(st->GTS_count == 3);
    CHECK(!strcmp(st->GTS_name[0], "Documents") &&
	  !strcmp(st->GTS_selector[0], "/docs") &&
	  !strcmp(st->GTS_host[0], "gopher.test.net") && st->GTS_port[0] == 70);
    CHECK(!strcmp(st->GTS_name[1], "Read me") &&
	  !strcmp(st->GTS_selector[1], "/readme.txt") && st->GTS_port[1] == 7070);
    CHECK(!strcmp(st->GTS_name[2], "Games") && !st->GTS_selector[2][0] &&
	  !strcmp(st->GTS_host[2], "other.host.org") && st->GTS_port[2] == 70);
    CHECK(st->GTS_langOk);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
