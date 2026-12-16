/*
 * test_tcplink.c -- the TCP/IP driver (Driver/Socket/TCPIP) over a link
 * driver (Port32/Tests/Geode/lnkdrv) that mirrors the packets and loses,
 * reorders and cuts them as the test says: IP fragmentation and its
 * reassembly (in order, reversed, a fragment lost), and the retransmission
 * of TCP segments that were lost.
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

static void Fill(char *buf, int n, int seed)
{
    int i;

    for (i = 0; i < n; i++)
	buf[i] = (char) ((i + seed) * 7 + 3);
}

/* UDP datagrams larger than the link's MTU: the sender cuts them into
 * fragments, the receiver reassembles them; they may arrive reversed, a
 * lost fragment loses the datagram */
static void Fragments(void)
{
    word a, b;
    FullAddr to, from;
    char buf[4000], big[3000];
    int n;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(a && b && a != b);
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);
    HostAddr(&to, "10.0.0.2", 2000);

    Ctl(LC_RESET, 0);
    /* the link is opened first (a datagram does not open it); then a small
     * one: nothing is cut */
    CHECK(F(OpenFn, E_OPENMEDIUM)(&to.a, 600) == SE_NORMAL);
    n = F(SendFn, E_SEND)(a, "hello", 5, SSF_ADDRESS, &to.a);
    printf("send: %d, error %d\n", n, Err());
    CHECK(n == SE_NORMAL);
    memset(&from, 0, sizeof(from));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 300, SRF_ADDRESS, &from.a);
    CHECK(n == 5 && !memcmp(buf, "hello", 5));
    Ctl(LC_STATS, 0);
    printf("small: sent %u fragments %u\n", stats.sent, stats.fragments);
    CHECK(stats.fragments == 0);

    /* 3000 bytes over an MTU of 576: six fragments */
    Fill(big, sizeof(big), 1);
    Ctl(LC_RESET, 0);
    CHECK(F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 300, 0, NULL);
    CHECK(n == (int) sizeof(big) && !memcmp(buf, big, sizeof(big)));
    Ctl(LC_STATS, 0);
    printf("cut: sent %u, dropped %u, delivered %u, fragments %u, got %d\n", stats.sent, stats.dropped, stats.delivered,
	   stats.fragments, n);
    CHECK(stats.fragments >= 5);

    /* the first two fragments arrive the other way round */
    Fill(big, sizeof(big), 2);
    Ctl(LC_RESET, 0);
    Ctl(LC_REORDER, 1);
    CHECK(F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 300, 0, NULL);
    printf("reversed: got %d\n", n);
    CHECK(n == (int) sizeof(big) && !memcmp(buf, big, sizeof(big)));

    /* the third fragment is lost: no datagram; the next one is whole */
    Fill(big, sizeof(big), 3);
    Ctl(LC_RESET, 0);
    Ctl(LC_DROP_FRAGS, 4);
    CHECK(F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    CHECK(F(RecvFn, E_RECV)(b, buf, sizeof(buf), 120, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);
    Ctl(LC_STATS, 0);
    printf("lost: dropped %u delivered %u sent %u\n", stats.dropped, stats.delivered, stats.sent);
    CHECK(stats.dropped == 1);
    Ctl(LC_RESET, 0);
    Fill(big, sizeof(big), 4);
    /* the link may have been closed while nothing used it */
    CHECK(F(OpenFn, E_OPENMEDIUM)(&to.a, 600) == SE_NORMAL);
    n = F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a);
    if (n != SE_NORMAL)
	printf("second send: %d\n", n);
    CHECK(n == SE_NORMAL);
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 300, 0, NULL);
    CHECK(n == (int) sizeof(big) && !memcmp(buf, big, sizeof(big)));

    Ctl(LC_RESET, 0);
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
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

/* TCP segments that are lost are sent again */
static void Retransmit(void)
{
    word l, c, a;
    char buf[8000], data[6000];
    int n, total, i;
    dword t0;

    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    CHECK(F(BindFn, E_BIND)(l, Port(4000), 0) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_NORMAL);
    c = F(CreateFn, E_CREATE)(SDT_STREAM);
    HostAddr(&cl.addr, "10.0.0.2", 4000);
    cl.sock = c;
    cl.done = 0;
    cl.result = -1;
    Ctl(LC_RESET, 0);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ConnectThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    a = F(AcceptFn, E_ACCEPT)(l, 1200);
    CHECK(a != 0 && a != l && a != c);
    for (i = 0; i < 400 && !cl.done; i++)
	TimerSleep(3);
    CHECK(cl.done && cl.result == SE_NORMAL);
    if (!a || cl.result != SE_NORMAL)
	return;

    /* two data segments are lost: the sender's timer sends them again */
    Fill(data, sizeof(data), 5);
    Ctl(LC_RESET, 0);
    Ctl(LC_DROP_DATA, 2);
    CHECK(F(SendFn, E_SEND)(c, data, 3000, 0, NULL) == SE_NORMAL);
    total = 0;
    t0 = TimerGetCount();
    while (total < 3000 && TimerGetCount() - t0 < 3600) {
	n = F(RecvFn, E_RECV)(a, buf + total, sizeof(buf) - total, 300, 0,
			      NULL);
	if (n < 0)
	    break;
	total += n;
    }
    Ctl(LC_STATS, 0);
    printf("retransmit: got %d in %lu ticks, dropped %u, sent %u\n", total,
	   (unsigned long) (TimerGetCount() - t0), stats.dropped, stats.sent);
    CHECK(total == 3000 && !memcmp(buf, data, 3000));
    CHECK(stats.dropped == 2);

    /* and the other way, with a delay on the link */
    Fill(data, sizeof(data), 6);
    Ctl(LC_RESET, 0);
    Ctl(LC_DROP_DATA, 1);
    Ctl(LC_DELAY, 2);
    CHECK(F(SendFn, E_SEND)(a, data, 2000, 0, NULL) == SE_NORMAL);
    total = 0;
    t0 = TimerGetCount();
    while (total < 2000 && TimerGetCount() - t0 < 3600) {
	n = F(RecvFn, E_RECV)(c, buf + total, sizeof(buf) - total, 300, 0,
			      NULL);
	if (n < 0)
	    break;
	total += n;
    }
    printf("back: got %d\n", total);
    CHECK(total == 2000 && !memcmp(buf, data, 2000));
    Ctl(LC_RESET, 0);

    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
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
    strcat(top, "TCPLINKTOP");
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
    Fragments();
    Retransmit();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
