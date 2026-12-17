/*
 * test_dhcp.c -- the DHCP client of the TCP/IP driver (Driver/Socket/TCPIP/
 * tcpipDhcp.goc) against the DHCP server of the test link driver
 * (Tests/Geode/lnkdrv): the link has no address of its own; the server
 * ignores a DISCOVER, offers an address that is in use (DECLINE), refuses a
 * REQUEST (NAK), then gives a lease; the lease is renewed, runs out when
 * nobody answers, and is refused at its renewal.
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
    ui_geode[], config_geode[], color_geode[], lnkdrv_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, lnkdrv_geode_size;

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
typedef int BindDomFn(word, SPort, word, const char *);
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

/* the address of a host behind the test link: the link address (four
 * bytes, the driver ignores them) and the four bytes of the IP address */
static void HostAddr(FullAddr *a, const char *host, word port)
{
    unsigned v[4] = { 0, 0, 0, 0 };

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[0] = 4;
    a->bytes[1] = 0;
    a->bytes[2] = 'l';
    a->bytes[3] = 'n';
    a->bytes[4] = 'k';
    a->bytes[5] = 0;
    a->bytes[6] = v[0];
    a->bytes[7] = v[1];
    a->bytes[8] = v[2];
    a->bytes[9] = v[3];
    a->a.addressSize = 10;
}

static int Err(void) __attribute__((unused));
static int Err(void)
{
    return ThreadGetError();
}

/* the link driver's control function (Tests/Geode/lnkdrv.c) */
#define LNK_CONTROL	0x100
enum { LC_MTU = 1, LC_DROP_DATA, LC_DROP_FRAGS, LC_REORDER, LC_STATS,
       LC_DELAY, LC_RESET };
static DriverStrategy *lnk;
static struct { word sent, dropped, delivered, fragments; } stats;

static void Ctl(word cmd, word arg)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = cmd;
    r.DR_cx = arg;
    lnk(LNK_CONTROL, &r);
    if (cmd == LC_STATS) {
	stats.sent = (word) r.DR_cx;
	stats.dropped = (word) r.DR_dx;
	stats.delivered = (word) r.DR_bx;
	stats.fragments = (word) r.DR_bp;
    }
}

static word DhcpCtl(word cmd, word cx, word dx, word bx, DriverRegs *out)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = cmd;
    r.DR_cx = cx;
    r.DR_dx = dx;
    r.DR_bx = bx;
    lnk(LNK_CONTROL, &r);
    if (out)
	*out = r;
    return 0;
}

#define LC_DHCP_ON	8
#define LC_DHCP_LEASE	9
#define LC_DHCP_BEHAVE	10
#define LC_DHCP_STATS	11
#define DB_IGNORE_DISCOVER	1
#define DB_NAK_REQUEST		2
#define DB_INUSE_OFFER		4
#define DB_IGNORE_RENEW		8
#define DB_NAK_RENEW		16

static struct { word discovers, requests, renewals, declines, acks; } ds;

static void DhcpStats(void)
{
    DriverRegs r;

    DhcpCtl(LC_DHCP_STATS, 0, 0, 0, &r);
    ds.discovers = (word) r.DR_ax;
    ds.requests = (word) r.DR_bx;
    ds.renewals = (word) r.DR_cx;
    ds.declines = (word) r.DR_dx;
    ds.acks = (word) r.DR_si;
}

/* a datagram to the address the server gave us, and back */
static int Loopback(const char *host, word port)
{
    word a, b;
    FullAddr to;
    char buf[64];
    int n, ok;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    if (F(BindFn, E_BIND)(b, Port(port), 0) != SE_NORMAL) {
	F(CloseFn, E_CLOSE)(a);
	F(CloseFn, E_CLOSE)(b);
	return 0;
    }
    HostAddr(&to, host, port);
    n = F(SendFn, E_SEND)(a, "dhcp", 4, SSF_ADDRESS, &to.a);
    ok = n == SE_NORMAL &&
	F(RecvFn, E_RECV)(b, buf, sizeof(buf), 300, 0, NULL) == 4 &&
	!memcmp(buf, "dhcp", 4);
    F(CloseFn, E_CLOSE)(a);
    F(CloseFn, E_CLOSE)(b);
    return ok;
}

/* is the link closed: a datagram to the lease's address is refused */
static int WaitClosed(int seconds)
{
    word a;
    FullAddr to;
    int i, closed = 0;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    HostAddr(&to, "10.0.0.77", 2100);
    for (i = 0; i < seconds * 2 && !closed; i++) {
	TimerSleep(30);
	closed = F(SendFn, E_SEND)(a, "x", 1, SSF_ADDRESS, &to.a) !=
	    SE_NORMAL;
    }
    F(CloseFn, E_CLOSE)(a);
    return closed;
}

/* the first lease: the server ignores the first DISCOVER, the offered
 * address is in use (DECLINE), the first REQUEST is refused (NAK); the lease
 * is 9 seconds, renewed at 2 and 5 */
static word hold;

static void Lease(void)
{
    FullAddr to;
    int e;

    /* a socket that stays: the driver is not unloaded while the lease runs */
    hold = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(hold && F(BindDomFn, E_BINDDOM)(hold, Port(1999), 0, "tcpip") ==
	  SE_NORMAL);
    DhcpCtl(LC_DHCP_ON, 1, 0, 0, NULL);
    DhcpCtl(LC_DHCP_LEASE, 9, 2, 5, NULL);
    DhcpCtl(LC_DHCP_BEHAVE, DB_IGNORE_DISCOVER | DB_INUSE_OFFER |
	    DB_NAK_REQUEST, 0, 0, NULL);
    HostAddr(&to, "10.0.0.2", 2000);
    e = F(OpenFn, E_OPENMEDIUM)(&to.a, 1500);
    printf("open: %d\n", e);
    CHECK(e == SE_NORMAL);
    DhcpStats();
    printf("lease: %u discovers, %u requests, %u declines, %u answers\n",
	   ds.discovers, ds.requests, ds.declines, ds.acks);
    CHECK(ds.discovers == 4 && ds.requests == 2 && ds.declines == 1);
    CHECK(Loopback("10.0.0.77", 2000));
}

/* the lease is renewed at T1 by a unicast request */
static void Renew(void)
{
    int i;

    for (i = 0; i < 40; i++) {
	DhcpStats();
	if (ds.renewals)
	    break;
	TimerSleep(30);
    }
    printf("renewed: %u renewals\n", ds.renewals);
    CHECK(ds.renewals >= 1);
    CHECK(Loopback("10.0.0.77", 2001));
}

/* nobody answers the renewals: the lease runs out and the link closes */
static void Expire(void)
{
    DhcpCtl(LC_DHCP_BEHAVE, DB_IGNORE_RENEW, 0, 0, NULL);
    CHECK(WaitClosed(40));
    printf("expired: the link is closed\n");
}

/* a new link, a new lease; then the server refuses to renew it */
static void Refused(void)
{
    FullAddr to;
    int e;

    DhcpCtl(LC_DHCP_BEHAVE, 0, 0, 0, NULL);
    HostAddr(&to, "10.0.0.2", 2000);
    e = F(OpenFn, E_OPENMEDIUM)(&to.a, 1500);
    printf("reopen: %d\n", e);
    CHECK(e == SE_NORMAL);
    CHECK(Loopback("10.0.0.77", 2002));
    DhcpCtl(LC_DHCP_BEHAVE, DB_NAK_RENEW, 0, 0, NULL);
    CHECK(WaitClosed(20));
    DhcpStats();
    printf("refused: %u renewals, link closed\n", ds.renewals);
    CHECK(ds.renewals >= 1);
    F(CloseFn, E_CLOSE)(hold);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, drv;
    int i;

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
    strcat(top, "DHCPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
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
    InitFileWriteStringSection("socket", "domains", "tcpip");
    InitFileWriteInteger("socket", "driverCloseDelay", 1);
    InitFileWriteInteger("tcpip", "dhcpTimeout", 60);
    /* the lease runs for seconds: the driver stays loaded meanwhile (the
     * socket library closes an unused driver after this many seconds) */
    InitFileWriteInteger("socket", "driverCloseDelay", 120);
    InitFileWriteString("tcpip", "driver", "tcpip.geo");
    InitFileWriteInteger("tcpip", "driverType", 0);
    InitFileWriteString("tcpip", "link", "lnkdrv.geo");
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    {
	GeodeHandle cf = GeodeUseLibrary("config.geo", 0, 0, &e);

	CHECK(cf != 0);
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
    FilePushDir();
    CHECK(FileSetCurrentPath(SP_SYSTEM, "socket") != 0);
    drv = GeodeUseDriver("lnkdrv.geo", SOCKET_PROTO_MAJOR, SOCKET_PROTO_MINOR,
			 &e);
    FilePopDir();
    CHECK(drv != 0);
    if (!drv) {
	printf("lnkdrv.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    lnk = DriverStrategyOf(GeodeInfoDriver(drv));
    FileSetStandardPath(SP_TOP);
    Ctl(LC_RESET, 0);
    Lease();
    Renew();
    Expire();
    Refused();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
