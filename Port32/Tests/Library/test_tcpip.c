/*
 * test_tcpip.c -- the TCP/IP socket driver (Driver/Socket/TCPIP, tcpip.geo)
 * under the socket library: UDP datagrams over the loopback link (the
 * addresses 127.x.x.x, a link that needs no link driver), the driver's
 * answers to the library (address size, resolving a dotted address, the
 * medium list, no address controller yet), streams and ICMP port unreachable for a
 * datagram nobody listens at.
 *
 * The library loads the driver of the domain "tcpip" from SYSTEM/SOCKET as
 * [tcpip] driver says, as a data driver (16 bit ports).  The driver's
 * thread, the input queue, IP, UDP and ICMP are what the datagrams go
 * through, and TCP: connect, accept, data both ways, a transfer larger than
 * the windows, half and full close, a refused connect.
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
    ui_geode[], config_geode[], color_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size;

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
#define F(type, n)	((type *) fn[n])

#define MANUF_16BIT	12		/* MANUFACTURER_ID_SOCKET_16BIT_PORT */

static SPort Port(word n)
{
    SPort p;

    p.port = n;
    p.manuf = MANUF_16BIT;
    return p;
}

/* the address of a host in the domain "tcpip" as the driver takes it:
 * the link address (size 0, the loopback link needs none) and the four
 * bytes of the IP address (SocketResolve gives this to a client) */
static void HostAddr(FullAddr *a, const char *host, word port)
{
    unsigned v[4] = { 0, 0, 0, 0 };

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[0] = a->bytes[1] = 0;
    a->bytes[2] = v[0];
    a->bytes[3] = v[1];
    a->bytes[4] = v[2];
    a->bytes[5] = v[3];
    a->a.addressSize = 6;
}

static int Err(void)
{
    return ThreadGetError();
}

static void Datagrams(void)
{
    word a, b;
    FullAddr to;
    FullAddr from;
    char buf[4000], big[3000];
    int n, i;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(a && b && a != b);
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);

    /* a datagram to a host on the loopback link: IP, UDP, the input queue
     * and the driver's thread are in between */
    HostAddr(&to, "127.0.0.1", 2000);
    CHECK(F(SendFn, E_SEND)(a, "hello", 5, SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    memset(&from, 0, sizeof(from));
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 120, SRF_ADDRESS, &from.a);
    CHECK(n == 5 && Err() == SE_NORMAL && !memcmp(buf, "hello", 5));
    CHECK(from.a.port >= 0x8000 && from.a.manuf == MANUF_16BIT);
    /* the sender's address is that of the loopback host: the IP address
     * alone (the receiver does not get a link address of the loopback) */
    CHECK(from.bytes[0] == 127 && from.bytes[3] == 1);

    /* the reply goes to the sender's port, and is lost there: a is bound
     * to an implicit port, which no socket receives on (ICMP port
     * unreachable comes back to it) */
    HostAddr(&to, "127.0.0.1", from.a.port);
    CHECK(F(SendFn, E_SEND)(b, "pong", 4, SSF_ADDRESS, &to.a) == SE_NORMAL);
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 20, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* a long datagram and a short one, in order */
    for (i = 0; i < (int) sizeof(big); i++)
	big[i] = (char) (i * 7 + 3);
    HostAddr(&to, "127.0.0.1", 2000);
    CHECK(F(SendFn, E_SEND)(a, big, sizeof(big), SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    CHECK(F(SendFn, E_SEND)(a, "x", 1, SSF_ADDRESS, &to.a) == SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == (int) sizeof(big) && !memcmp(buf, big, sizeof(big)));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 1 && buf[0] == 'x');

    /* a datagram to a port nobody binds: nothing comes back, nothing
     * breaks, the next datagram arrives */
    HostAddr(&to, "127.0.0.1", 2999);
    CHECK(F(SendFn, E_SEND)(a, "lost", 4, SSF_ADDRESS, &to.a) == SE_NORMAL);
    TimerSleep(30);
    HostAddr(&to, "127.0.0.1", 2000);
    CHECK(F(SendFn, E_SEND)(a, "after", 5, SSF_ADDRESS, &to.a) ==
	  SE_NORMAL);
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "after", 5));

    /* an address that is no address (and no name the resolver would
     * find: it has no name server) */
    HostAddr(&to, "0.0.0.0", 2000);
    CHECK(F(SendFn, E_SEND)(a, "no", 2, SSF_ADDRESS, &to.a) != SE_NORMAL);

    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
}

/* a stream: connect (from a thread, the connect waits for the accept),
 * accept, data in both directions, a transfer larger than the windows and
 * queues, half and full close */
static struct {
    word	sock;
    FullAddr	addr;
    volatile int result, done;
} cl;

static word ConnectThread(word arg)
{
    (void) arg;
    cl.result = F(ConnectFn, E_CONNECT)(cl.sock, &cl.addr.a, 600);
    cl.done = 1;
    return 0;
}

static void StartConnect(word sock, word port)
{
    HostAddr(&cl.addr, "127.0.0.1", port);
    cl.sock = sock;
    cl.done = 0;
    cl.result = -1;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ConnectThread, 4096,
		       GeodeGetProcessHandle()) != 0);
}

static void WaitConnect(void)
{
    int i;

    for (i = 0; i < 400 && !cl.done; i++)
	TimerSleep(3);
    CHECK(cl.done);
}

#define BIG	30000
static struct {
    word	sock;
    volatile int sent, done;
} snd;

static word SendThread(word arg)
{
    char chunk[1000];
    int i, k;

    (void) arg;
    for (i = 0; i < BIG / 1000; i++) {
	for (k = 0; k < 1000; k++)
	    chunk[k] = (char) ((i * 1000 + k) * 13 + 5);
	if (F(SendFn, E_SEND)(snd.sock, chunk, 1000, 0, NULL) != SE_NORMAL)
	    break;
	snd.sent += 1000;
    }
    snd.done = 1;
    return 0;
}

static void Streams(int type, word lport)
{
    word l, c, a;
    char buf[2000];
    int n, i, total, ok;
    dword t0;

    l = F(CreateFn, E_CREATE)(type);
    CHECK(F(BindFn, E_BIND)(l, Port(lport), 0) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_NORMAL);
    c = F(CreateFn, E_CREATE)(type);
    StartConnect(c, lport);
    a = F(AcceptFn, E_ACCEPT)(l, 600);
    CHECK(a != 0 && a != l && a != c);
    WaitConnect();
    CHECK(cl.result == SE_NORMAL);
    if (!a || cl.result != SE_NORMAL)
	return;

    /* data both ways */
    CHECK(F(SendFn, E_SEND)(c, "hello", 5, 0, NULL) == SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "hello", 5));
    CHECK(F(SendFn, E_SEND)(a, "pong", 4, 0, NULL) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(c, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "pong", 4));

    /* nothing there: the timeout */
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 10, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* a transfer larger than the windows: the sender waits for acks */
    snd.sock = c;
    snd.sent = snd.done = 0;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, SendThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    total = 0;
    ok = 1;
    t0 = TimerGetCount();
    while (total < BIG && TimerGetCount() - t0 < 3000) {
	n = F(RecvFn, E_RECV)(a, buf, type == SDT_STREAM ? 1500 : 2000,
			      120, 0, NULL);
	if (n <= 0)
	    break;
	for (i = 0; i < n; i++)
	    if (buf[i] != (char) ((total + i) * 13 + 5))
		ok = 0;
	total += n;
    }
    CHECK(total == BIG && ok);
    for (i = 0; i < 100 && !snd.done; i++)
	TimerSleep(3);
    CHECK(snd.done && snd.sent == BIG);

    /* half close: what was sent comes, then the end; the other direction
     * still works */
    CHECK(F(SendFn, E_SEND)(c, "last", 4, 0, NULL) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSESEND)(c) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "last", 4));
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 120, 0, NULL) == 0 &&
	  Err() == SE_CONNECTION_CLOSED);
    CHECK(F(SendFn, E_SEND)(a, "reply", 5, 0, NULL) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(c, buf, sizeof(buf), 120, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "reply", 5));

    /* full close */
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
}

/* a connect to a port nobody listens at is refused (RST) */
static void Refused(void)
{
    word c = F(CreateFn, E_CREATE)(SDT_STREAM);
    FullAddr to;

    HostAddr(&to, "127.0.0.1", 4999);
    CHECK(F(ConnectFn, E_CONNECT)(c, &to.a, 300) == SE_CONNECTION_REFUSED);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
}

static void Info(void)
{
    unsigned char res[32];
    unsigned char raw[16] = { 0, 0, '1', '2', '7', '.', '0', '.', '0', '.',
			      '9' };
    MemHandle mh;
    int n;

    /* the address size and the address controller class (AddrCtrl: the
     * class itself is covered by app.ipactest) */
    CHECK(F(SizeFn, E_ADDRSIZE)("tcpip") == 4);
    CHECK(F(CtrlFn, E_ADDRCTRL)("tcpip") != NULL);

    /* resolving a dotted address: the link size, the IP address */
    memset(res, 0xee, sizeof(res));
    n = F(ResFn, E_RESOLVE)("tcpip", raw, 11, res, sizeof(res));
    CHECK(n == 6 && res[0] == 0 && res[1] == 0 && res[2] == 127 &&
	  res[3] == 0 && res[4] == 0 && res[5] == 9);
    /* an invalid one */
    raw[2] = '3';
    raw[3] = '0';
    raw[4] = '0';
    raw[5] = '.';
    CHECK(F(ResFn, E_RESOLVE)("tcpip", raw, 7, res, sizeof(res)) == 0);

    /* the media the driver is good for: a serial cable and a modem */
    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    CHECK(mh != 0);
    if (mh) {
	typedef word MediaFn(const char *, unsigned long long);
	word ch = F(MediaFn, E_GETMEDIA)("tcpip", ConstructOptr(mh, 0));

	CHECK(ch != 0);
	if (ch) {
	    optr arr = ConstructOptr(mh, ch);
	    word size;

	    MemLock(mh);
	    CHECK(ChunkArrayGetCount(arr) == 2);
	    CHECK(((MediumType *) ChunkArrayElementToPtr(arr, 0, &size))
		      ->MET_id == GMID_SERIAL_CABLE);
	    CHECK(((MediumType *) ChunkArrayElementToPtr(arr, 1, &size))
		      ->MET_id == GMID_DATA_MODEM);
	    MemUnlock(mh);
	}
	MemFree(mh);
    }
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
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
    strcat(top, "TCPIPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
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
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    {
	GeodeHandle cf = GeodeUseLibrary("config.geo", 0, 0, &e);

	if (!cf)
	    printf("config.geo: GeodeLoadError %d\n", (int) e);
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
    FileSetStandardPath(SP_TOP);
    Datagrams();
    Info();
    Streams(SDT_STREAM, 4000);
    Streams(SDT_SEQ_PACKET, 4001);
    Refused();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
