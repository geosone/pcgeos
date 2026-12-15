/*
 * test_socket.c -- the socket library (Library/Socket, socket.geo) with the
 * loopback driver (Driver/Socket/Loopback), called through its entries (the
 * order of socket32.gp, that of socket.gp): datagram sockets and the
 * sequenced ones (streams and sequenced packets).
 *
 * The library loads the driver of the domain "loopback" from
 * SYSTEM/SOCKET as [loopback] driver says, first as a data driver (16 bit
 * ports), then, after the driver was closed again ([socket]
 * driverCloseDelay), as a link driver (packets with a LinkDataPacket):
 *   - bind (twice, a port in use), bind in a domain, an unknown domain;
 *   - send with an address (the sender is bound to an implicit port),
 *     receive with the address of the sender, the data, a timeout;
 *   - a datagram that is longer than the buffer, a peek, a connected
 *     socket, several datagrams in order;
 *   - interrupting a receive from another thread;
 *   - closing, the driver is closed after the delay and loaded again;
 *   - streams and sequenced packets: listen, connect (from a thread),
 *     accept, the names, send and receive (a stream joins, a packet does
 *     not), peek, the options, check ready, a refused connection, half
 *     close, close (the ports are free again), reset.
 *   - the domain and medium queries, resolving, load-on-message requests
 *     (the ini file, the listen queue, a request read from the ini file).
 * The loopback driver is a data driver in the first pass, a link driver
 * (with the connection control packets of the library) in the second.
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

extern const unsigned char socket_geode[], netutils_geode[], loopback_geode[],
    ansic_geode[], math_geode[], ui_geode[], config_geode[], color_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    loopback_geode_size, ansic_geode_size, math_geode_size, ui_geode_size,
    config_geode_size, color_geode_size;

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
#define SC_READ		0
#define SC_WRITE	1
#define SC_ACCEPT	2
#define SO_RECV_BUF	0
#define SO_SEND_BUF	2
#define SO_LINGER	0xa
#define SSF_ADDRESS	0x8000
#define SRF_ADDRESS	0x8000
#define SRF_PEEK	0x2000
#define NO_TIMEOUT	(-1)

enum { SE_NORMAL = 0, SE_PORT_IN_USE = 2, SE_SOCKET_ALREADY_BOUND = 5,
       SE_CONNECTION_REFUSED = 9, SE_CONNECTION_CLOSED = 11,
       SE_TIMED_OUT = 13, SE_UNKNOWN_DOMAIN = 15,
       SE_SOCKET_NOT_CONNECTED = 17, SE_SOCKET_ALREADY_CLOSED = 18,
       SE_SOCKET_BUSY = 19, SE_DOMAIN_REQUIRES_16BIT_PORTS = 22,
       SE_CONNECTION_ERROR = 23, SE_INTERRUPT = 32, SE_PORT_NOT_LISTENING = 33,
       SE_LISTEN_QUEUE_EMPTY = 34, SE_NOT_IMPLEMENTED = 39,
       SE_INFO_NOT_AVAILABLE = 21
};

typedef struct { word port, manuf; } SPort;
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int BindDomFn(word, SPort, word, const char *);
typedef int ConnectFn(word, SAddr *, int);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
typedef int ListenFn(word, int);
typedef int CheckListenFn(SPort, char *, int);
typedef unsigned short AcceptFn(word, int);
typedef int NameFn(word, SAddr *);
typedef struct { word sock; unsigned char cond, reserved; } CheckReq;
typedef int CheckReadyFn(CheckReq *, int, int);
typedef int GetOptFn(word, int);
typedef int AddLoadFn(SPort, int, word, const char *);
typedef int AddLoadDomFn(SPort, int, word, const char *, const char *);
typedef int RemLoadFn(SPort);
typedef int RemLoadDomFn(SPort, const char *);
typedef word ArrayFn(unsigned long long);
typedef int MediumFn(const char *, unsigned char *, int *, MediumAndUnit *);
typedef void SetOptFn(word, int, int);
#define F(type, n)	((type *) fn[n])

static word manuf;			/* the port space of this pass */

static SPort Port(word n)
{
    SPort p;

    p.port = n;
    p.manuf = manuf;
    return p;
}

static void Addr(SAddr *a, const char *domain, word port)
{
    memset(a, 0, sizeof(*a));
    a->port = port;
    a->manuf = manuf;
    a->domain = (char *) domain;
    a->domainSize = strlen(domain) + 1;
}

static int Err(void)
{
    return ThreadGetError();
}

static word interruptTarget;

static word InterruptThread(word arg)
{
    (void) arg;
    TimerSleep(30);
    F(CloseFn, E_INTERRUPT)(interruptTarget);
    return 0;
}

static void Datagrams(void)
{
    word a, b, c;
    SAddr to, from;
    char buf[64];
    int n, e;
    dword t0, t1;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    c = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(a && b && c && a != b && b != c);

    /* binding */
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);
    CHECK(F(BindFn, E_BIND)(b, Port(2001), 0) == SE_SOCKET_ALREADY_BOUND);
    CHECK(F(BindFn, E_BIND)(c, Port(2000), 0) == SE_PORT_IN_USE);
    CHECK(F(BindDomFn, E_BINDDOM)(c, Port(3000), 0, "loopback") ==
	  SE_NORMAL);

    /* a datagram: the sender is bound to an implicit port */
    Addr(&to, "loopback", 2000);
    CHECK(F(SendFn, E_SEND)(a, "hello", 5, SSF_ADDRESS, &to) == SE_NORMAL);
    memset(&from, 0, sizeof(from));
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 60, SRF_ADDRESS, &from);
    CHECK(n == 5 && Err() == SE_NORMAL && !memcmp(buf, "hello", 5));
    CHECK(from.port >= 0x8000 && from.manuf == manuf);

    /* the reply goes to the sender's port: bind a, send back */
    Addr(&to, "loopback", from.port);
    CHECK(F(SendFn, E_SEND)(b, "pong", 4, SSF_ADDRESS, &to) == SE_NORMAL);
    /* a is bound to an implicit port, which no socket receives on */
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 10, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* nothing queued: the timeout (ticks) */
    t0 = TimerGetCount();
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 30, 0, NULL);
    t1 = TimerGetCount();
    CHECK(n == 0 && Err() == SE_TIMED_OUT);
    CHECK(t1 - t0 >= 25 && t1 - t0 < 120);

    /* longer than the buffer: the rest is lost */
    Addr(&to, "loopback", 2000);
    CHECK(F(SendFn, E_SEND)(a, "0123456789", 10, SSF_ADDRESS, &to) ==
	  SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, 4, 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "0123", 4));
    CHECK(F(RecvFn, E_RECV)(b, buf, sizeof(buf), 5, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* a peek leaves the datagram, the size is the packet's */
    CHECK(F(SendFn, E_SEND)(a, "peek", 4, SSF_ADDRESS, &to) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(b, buf, 2, 60, SRF_PEEK, NULL);
    CHECK(n == 4 && !memcmp(buf, "pe", 2));
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "peek", 4));

    /* several datagrams come in order, one for each receive */
    for (e = 0; e < 5; e++) {
	char m[2] = { 'a' + e, 0 };

	CHECK(F(SendFn, E_SEND)(a, m, 1, SSF_ADDRESS, &to) == SE_NORMAL);
    }
    for (e = 0; e < 5; e++) {
	n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 60, 0, NULL);
	CHECK(n == 1 && buf[0] == 'a' + e);
    }

    /* a connected socket: no address to send */
    CHECK(F(SendFn, E_SEND)(a, "x", 1, 0, NULL) == SE_SOCKET_NOT_CONNECTED);
    CHECK(F(ConnectFn, E_CONNECT)(a, &to, 0) == SE_NORMAL);
    CHECK(F(SendFn, E_SEND)(a, "conn", 4, 0, NULL) == SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "conn", 4));

    /* the port bound in the domain */
    Addr(&to, "loopback", 3000);
    CHECK(F(SendFn, E_SEND)(b, "dom", 3, SSF_ADDRESS, &to) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(c, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 3 && !memcmp(buf, "dom", 3));

    /* a domain that is not there */
    Addr(&to, "nowhere", 2000);
    CHECK(F(SendFn, E_SEND)(a, "no", 2, SSF_ADDRESS, &to) ==
	  SE_UNKNOWN_DOMAIN);

    /* a receive that waits is interrupted from another thread */
    interruptTarget = b;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, InterruptThread, 4096,
		       GeodeGetProcessHandle()) != 0);
    t0 = TimerGetCount();
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), NO_TIMEOUT, 0, NULL);
    t1 = TimerGetCount();
    CHECK(n == 0 && Err() == SE_INTERRUPT);
    CHECK(t1 - t0 >= 25 && t1 - t0 < 200);

    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    /* a port is free again */
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
}

/* connect from a thread: the connect waits for the accept */
static struct {
    word	sock;
    SAddr	addr;
    int		timeout;
    volatile int result, done;
} cl;

static word ConnectThread(word arg)
{
    (void) arg;
    cl.result = F(ConnectFn, E_CONNECT)(cl.sock, &cl.addr, cl.timeout);
    cl.done = 1;
    return 0;
}

static void StartConnect(word sock, word port, int timeout)
{
    Addr(&cl.addr, "loopback", port);
    cl.sock = sock;
    cl.timeout = timeout;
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

/* a connection: the listener l, the connecting socket c, the accepted a */
static void Connection(int delivery, word lport, word *conn, word *acc,
		       word *lis)
{
    word l, c, a;
    char dom[32];
    int n, i;

    l = F(CreateFn, E_CREATE)(delivery);
    CHECK(F(BindFn, E_BIND)(l, Port(lport), 0) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_SOCKET_BUSY);
    n = F(CheckListenFn, E_CHECKLISTEN)(Port(lport), dom, sizeof(dom));
    CHECK(n == 0 && Err() == SE_LISTEN_QUEUE_EMPTY);
    c = F(CreateFn, E_CREATE)(delivery);
    StartConnect(c, lport, 300);
    for (i = 0, n = 0; i < 200 && !n; i++) {
	memset(dom, 0, sizeof(dom));
	n = F(CheckListenFn, E_CHECKLISTEN)(Port(lport), dom, sizeof(dom));
	if (!n)
	    TimerSleep(3);
    }
    CHECK(n == 8 && !strncmp(dom, "loopback", 8));
    a = F(AcceptFn, E_ACCEPT)(l, 300);
    CHECK(a != 0 && a != l && a != c);
    WaitConnect();
    CHECK(cl.result == SE_NORMAL);
    *conn = c;
    *acc = a;
    *lis = l;
}

static void Streams(int delivery, word lport)
{
    word l, c, a, x;
    SAddr peer, name;
    char buf[64], dom[32];
    int n;
    CheckReq req[2];
    int stream = delivery == SDT_STREAM;

    Connection(delivery, lport, &c, &a, &l);
    if (!a)
	return;

    /* the names of the ends */
    memset(&peer, 0, sizeof(peer));
    peer.domain = dom;
    peer.domainSize = sizeof(dom);
    CHECK(F(NameFn, E_PEER)(a, &peer) == SE_NORMAL);
    CHECK(peer.port >= 0x8000 && peer.manuf == manuf);
    CHECK(!strcmp(dom, "loopback") && peer.domainSize == 9);
    CHECK(peer.addressSize == 0);
    memset(&name, 0, sizeof(name));
    name.domain = dom;
    name.domainSize = sizeof(dom);
    CHECK(F(NameFn, E_NAME)(c, &name) == SE_NORMAL);
    CHECK(name.port == peer.port && name.manuf == manuf);
    CHECK(F(NameFn, E_PEER)(c, &name) == SE_NORMAL);
    CHECK(name.port == lport && name.manuf == manuf);
    CHECK(F(NameFn, E_PEER)(l, &name) == SE_SOCKET_NOT_CONNECTED);

    /* data both ways */
    CHECK(F(SendFn, E_SEND)(c, "hello", 5, 0, NULL) == SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "hello", 5));
    CHECK(F(SendFn, E_SEND)(a, "pong", 4, 0, NULL) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(c, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "pong", 4));

    /* a stream joins what was sent, packets stay packets */
    CHECK(F(SendFn, E_SEND)(c, "ab", 2, 0, NULL) == SE_NORMAL);
    CHECK(F(SendFn, E_SEND)(c, "cd", 2, 0, NULL) == SE_NORMAL);
    memset(buf, 0, sizeof(buf));
    if (stream) {
	n = F(RecvFn, E_RECV)(a, buf, 3, 60, 0, NULL);
	CHECK(n == 3 && !memcmp(buf, "abc", 3));
	n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL);
	CHECK(n == 1 && buf[0] == 'd');
    } else {
	n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL);
	CHECK(n == 2 && !memcmp(buf, "ab", 2));
	n = F(RecvFn, E_RECV)(a, buf, 1, 60, 0, NULL);
	CHECK(n == 1 && buf[0] == 'c');		/* the rest of "cd" is lost */
	CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 5, 0, NULL) == 0 &&
	      Err() == SE_TIMED_OUT);
    }

    /* a peek leaves the data */
    CHECK(F(SendFn, E_SEND)(c, "peek", 4, 0, NULL) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(a, buf, 2, 60, SRF_PEEK, NULL);
    CHECK(n == 4 && !memcmp(buf, "pe", 2));
    n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "peek", 4));

    /* nothing there: the timeout */
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 10, 0, NULL) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* check ready: nothing, then data for the second request, write */
    req[0].sock = c;
    req[0].cond = SC_READ;
    req[1].sock = a;
    req[1].cond = SC_READ;
    req[0].reserved = req[1].reserved = 0;
    CHECK(F(CheckReadyFn, E_CHECKREADY)(req, 2, 10) == 0 &&
	  Err() == SE_TIMED_OUT);
    CHECK(F(SendFn, E_SEND)(c, "x", 1, 0, NULL) == SE_NORMAL);
    CHECK(F(CheckReadyFn, E_CHECKREADY)(req, 2, 30) == 1);
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL) == 1);
    req[1].cond = SC_WRITE;
    CHECK(F(CheckReadyFn, E_CHECKREADY)(req, 2, 30) == 1);
    req[0].sock = l;
    req[0].cond = SC_ACCEPT;
    CHECK(F(CheckReadyFn, E_CHECKREADY)(req, 1, 5) == 0 &&
	  Err() == SE_TIMED_OUT);

    /* the options */
    CHECK(F(GetOptFn, E_GETOPT)(a, SO_LINGER) == 0);
    F(SetOptFn, E_SETOPT)(a, SO_LINGER, 1);
    CHECK(F(GetOptFn, E_GETOPT)(a, SO_LINGER) == 1);
    F(SetOptFn, E_SETOPT)(a, SO_LINGER, 0);
    CHECK(F(GetOptFn, E_GETOPT)(a, SO_LINGER) == 0);
    F(SetOptFn, E_SETOPT)(a, SO_RECV_BUF, 8000);
    CHECK(F(GetOptFn, E_GETOPT)(a, SO_RECV_BUF) == 8000);
    F(SetOptFn, E_SETOPT)(a, SO_SEND_BUF, 6000);
    CHECK(F(GetOptFn, E_GETOPT)(a, SO_SEND_BUF) == 6000);

    /* half close: the data sent before come, then the end */
    CHECK(F(SendFn, E_SEND)(c, "last", 4, 0, NULL) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSESEND)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSESEND)(c) == SE_SOCKET_ALREADY_CLOSED);
    CHECK(F(SendFn, E_SEND)(c, "no", 2, 0, NULL) == SE_CONNECTION_CLOSED);
    n = F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 4 && !memcmp(buf, "last", 4));
    CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 60, 0, NULL) == 0 &&
	  Err() == SE_CONNECTION_CLOSED);
    /* the other direction still works */
    CHECK(F(SendFn, E_SEND)(a, "reply", 5, 0, NULL) == SE_NORMAL);
    n = F(RecvFn, E_RECV)(c, buf, sizeof(buf), 60, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "reply", 5));

    /* closing both: the sockets are gone, the port is free again */
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
    x = F(CreateFn, E_CREATE)(delivery);
    CHECK(F(BindFn, E_BIND)(x, Port(lport), 0) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(x) == SE_NORMAL);
}

/* connections that are refused or reset */
static void StreamErrors(word lport)
{
    word l, c, a, x;
    char buf[16];

    /* nobody listens */
    c = F(CreateFn, E_CREATE)(SDT_STREAM);
    Addr(&cl.addr, "loopback", lport + 1);
    CHECK(F(ConnectFn, E_CONNECT)(c, &cl.addr, 100) == SE_CONNECTION_REFUSED);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);

    /* a socket that does not listen can not accept; send needs a
     * connection */
    c = F(CreateFn, E_CREATE)(SDT_STREAM);
    CHECK(F(AcceptFn, E_ACCEPT)(c, 5) == 0 &&
	  Err() == 7 /* SE_SOCKET_NOT_LISTENING */);
    CHECK(F(SendFn, E_SEND)(c, "x", 1, 0, NULL) == SE_SOCKET_NOT_CONNECTED);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);

    /* an accept that times out */
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    CHECK(F(BindFn, E_BIND)(l, Port(lport), 0) == SE_NORMAL);
    CHECK(F(ListenFn, E_LISTEN)(l, 1) == SE_NORMAL);
    CHECK(F(AcceptFn, E_ACCEPT)(l, 10) == 0 && Err() == SE_TIMED_OUT);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);

    /* a reset: the other end sees the connection gone */
    Connection(SDT_STREAM, lport, &c, &a, &l);
    if (a) {
	CHECK(F(CloseFn, E_RESET)(c) == SE_NORMAL);
	CHECK(F(CloseFn, E_RESET)(c) == SE_SOCKET_ALREADY_CLOSED);
	CHECK(F(RecvFn, E_RECV)(a, buf, sizeof(buf), 20, 0, NULL) == 0);
	CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
	CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
	CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
    }
    x = F(CreateFn, E_CREATE)(SDT_STREAM);
    CHECK(F(BindFn, E_BIND)(x, Port(lport), 0) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(x) == SE_NORMAL);
}

/* ---- the domain and medium queries ---- */

static void Info(void)
{
    MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    word ch;
    optr arr;
    MediumAndUnit mau;
    SAddr a;
    word c, l, acc, size;
    unsigned char buf[16];
    int n, sz;
    MemHandle ra;
    SAddr *ras;

    /* the domains of the ini file */
    ch = F(ArrayFn, E_GETDOMAINS)(ConstructOptr(mh, 0));
    CHECK(ch != 0);
    arr = ConstructOptr(mh, ch);
    MemLock(mh);
    CHECK(ChunkArrayGetCount(arr) == 1);
    CHECK(!strcmp(ChunkArrayElementToPtr(arr, 0, &size), "loopback"));
    MemUnlock(mh);

    /* its media */
    typedef word MediaFn(const char *, unsigned long long);
    ch = F(MediaFn, E_GETMEDIA)("loopback", ConstructOptr(mh, 0));
    CHECK(ch != 0);
    arr = ConstructOptr(mh, ch);
    MemLock(mh);
    CHECK(ChunkArrayGetCount(arr) == 1);
    {
	MediumType *m = ChunkArrayElementToPtr(arr, 0, &size);

	CHECK(m->MET_id == GMID_LOOPBACK && m->MET_manuf == 0);
    }
    MemUnlock(mh);
    CHECK(F(MediaFn, E_GETMEDIA)("nonesuch", ConstructOptr(mh, 0)) == 0);
    MemFree(mh);

    /* the medium of an address, the address size and controller */
    Addr(&a, "loopback", 1);
    memset(&mau, 0xff, sizeof(mau));
    typedef int AMFn(SAddr *, MediumAndUnit *);
    CHECK(F(AMFn, E_ADDRMEDIUM)(&a, &mau) == SE_NORMAL);
    CHECK(mau.MU_medium.MET_id == GMID_LOOPBACK &&
	  mau.MU_medium.MET_manuf == 0 && mau.MU_unitType == MUT_NONE &&
	  mau.MU_unit == 0);
    typedef int SizeFn(const char *);
    CHECK(F(SizeFn, E_ADDRSIZE)("loopback") == 0);
    typedef void *CtrlFn(const char *);
    CHECK(F(CtrlFn, E_ADDRCTRL)("loopback") == NULL &&
	  Err() == SE_INFO_NOT_AVAILABLE);

    /* the preference controller the driver hands out (loopback.ui): a class
     * below PrefControlClass (SGIT_PREF_CTRL), no address controller */
    {
	GeodeHandle lb = GeodeFind("loopback", 8, 0, 0);
	DriverInfoStruct *di = lb ? GeodeInfoDriver(lb) : NULL;
	DriverRegs r;

	CHECK(di != NULL);
	if (di) {
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = SGIT_PREF_CTRL;
	    CHECK(!((DriverStrategy *) (void *) di->DIS_strategy)(
			DR_SOCKET_GET_INFO, &r));
	    CHECK(r.DR_farPtr != NULL &&
		  ((ClassStruct *) r.DR_farPtr)->Class_superClass != NULL);
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = SGIT_ADDR_CTRL;
	    CHECK(((DriverStrategy *) (void *) di->DIS_strategy)(
			DR_SOCKET_GET_INFO, &r));
	}
    }

    /* resolving: the address is its own result */
    typedef int ResFn(const char *, const void *, int, void *, int);
    memset(buf, 0, sizeof(buf));
    CHECK(F(ResFn, E_RESOLVE)("loopback", "abc", 3, buf, 8) == 3 &&
	  !memcmp(buf, "abc", 3));
    memset(buf, 0, sizeof(buf));
    CHECK(F(ResFn, E_RESOLVE)("loopback", "abc", 3, buf, 2) == 3 &&
	  buf[0] == 0);
    CHECK(F(ResFn, E_RESOLVE)("nonesuch", "abc", 3, buf, 8) == 0 &&
	  Err() != SE_NORMAL);
    typedef MemHandle CreFn(const char *, const void *, int);
    ra = F(CreFn, E_CREATERESOLVED)("loopback", "xyz", 3);
    CHECK(ra != 0);
    if (ra) {
	ras = MemLock(ra);
	CHECK(ras->addressSize == 3 && !memcmp(ras + 1, "xyz", 3) &&
	      !strcmp(ras->domain, "loopback"));
	MemFree(ra);
    }
    typedef int IntResFn(const char *, const void *, int);
    CHECK(F(IntResFn, E_INTRESOLVE)("loopback", "abc", 3) == SE_NORMAL);
    CHECK(F(IntResFn, E_INTRESOLVE)("nonesuch", "abc", 3) == SE_NORMAL);

    /* with a connection the domain is loaded and the medium connected */
    Connection(SDT_STREAM, 5030, &c, &acc, &l);
    sz = sizeof(buf);
    CHECK(F(MediumFn, E_CHECKMEDIUM)("loopback", buf, &sz, &mau) ==
	  SE_NORMAL);
    sz = sizeof(buf);
    CHECK(F(MediumFn, E_MEDIUMADDR)("loopback", buf, &sz, &mau) ==
	  SE_CONNECTION_ERROR);
    typedef int CloseMedFn(const char *, MediumAndUnit *, int);
    CHECK(F(CloseMedFn, E_CLOSEMEDIUM)("loopback", &mau, 0) == -1);
    CHECK(F(CloseMedFn, E_MEDIUMBUSY)("loopback", &mau, 1) == 0);
    CHECK(F(CloseMedFn, E_MEDIUMBUSY)("nonesuch", &mau, 1) == 0);
    typedef int OpenFn(SAddr *, int);
    CHECK(F(OpenFn, E_OPENMEDIUM)(&a, 10) != SE_NORMAL);
    {
	unsigned short bs = sizeof(buf);
	typedef int LLFn(SAddr *, unsigned char *, unsigned short *);

	CHECK(F(LLFn, E_RESOLVELINK)(&a, buf, &bs) == SE_NOT_IMPLEMENTED);
    }
    CHECK(F(CloseFn, E_CLOSE)(acc) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
    n = 0;
    (void) n;
}

/* ---- load on message ---- */

static const char *loadPrefix;
static int loadCount;

static Boolean _pascal CountCb(const char *s, word num, void *data)
{
    (void) num; (void) data;
    if (!strncmp(s, loadPrefix, strlen(loadPrefix)))
	loadCount++;
    return FALSE;
}

/* the requests of the ini file that start with the digits */
static int LoadStrings(const char *prefix)
{
    loadPrefix = prefix;
    loadCount = 0;
    InitFileEnumStringSection("socket", "LoadOnMsg", 0, CountCb, NULL);
    return loadCount;
}

static void LoadOnMsg(int pass)
{
    char buf[40], hex[32];
    TCHAR dir[260];
    word disk = FileGetCurrentPath(dir, sizeof(dir));
    SPort p;
    word l, c, a;
    int n;

    p = Port(6000);
    sprintf(hex, "7017%02X%02X", manuf & 0xff, manuf >> 8);
    CHECK(disk != 0);
    CHECK(F(CheckListenFn, E_CHECKLISTEN)(p, buf, sizeof(buf)) == 0 &&
	  Err() == SE_PORT_NOT_LISTENING);
    CHECK(F(AddLoadFn, E_ADDLOAD)(p, 1, disk, "NOSUCH.GEO") == SE_NORMAL);
    CHECK(LoadStrings(hex) == 1);
    /* the same request again replaces the first */
    CHECK(F(AddLoadFn, E_ADDLOAD)(p, 1, disk, "NOSUCH2.GEO") == SE_NORMAL);
    CHECK(LoadStrings(hex) == 1);
    CHECK(F(CheckListenFn, E_CHECKLISTEN)(p, buf, sizeof(buf)) == 0 &&
	  Err() == SE_LISTEN_QUEUE_EMPTY);

    /* a connection to the port starts the program (it is not there): with
     * a link driver the connection is refused, a data driver keeps it
     * for the program that listens later */
    c = F(CreateFn, E_CREATE)(SDT_STREAM);
    StartConnect(c, 6000, 300);
    if (pass == 0) {
	l = F(CreateFn, E_CREATE)(SDT_STREAM);
	for (n = 0; n < 100; n++) {
	    if (F(CheckListenFn, E_CHECKLISTEN)(p, buf, sizeof(buf)) != 0)
		break;
	    TimerSleep(3);
	}
	CHECK(n < 100);
	CHECK(F(BindFn, E_BIND)(l, p, 0) == SE_NORMAL);
	CHECK(F(ListenFn, E_LISTEN)(l, 2) == SE_NORMAL);
	a = F(AcceptFn, E_ACCEPT)(l, 300);
	CHECK(a != 0);
	WaitConnect();
	CHECK(cl.result == SE_NORMAL);
	CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
	CHECK(F(CloseFn, E_CLOSE)(l) == SE_NORMAL);
    } else {
	WaitConnect();
	CHECK(cl.result == SE_CONNECTION_REFUSED);
    }
    CHECK(F(CloseFn, E_CLOSE)(c) == SE_NORMAL);

    /* the request goes */
    CHECK(F(RemLoadFn, E_REMLOAD)(p) == SE_NORMAL);
    CHECK(LoadStrings(hex) == 0);
    CHECK(F(CheckListenFn, E_CHECKLISTEN)(p, buf, sizeof(buf)) == 0 &&
	  Err() == SE_PORT_NOT_LISTENING);

    /* in a domain */
    strcat(hex, "0800");
    CHECK(F(AddLoadDomFn, E_ADDLOADDOM)(p, 0, disk, "NOSUCH.GEO",
					"loopback") == SE_NORMAL);
    CHECK(LoadStrings(hex) == 1);
    CHECK(F(RemLoadDomFn, E_REMLOADDOM)(p, "loopback") == SE_NORMAL);
    CHECK(LoadStrings(hex) == 0);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
    int i, pass;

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
    strcat(top, "SOCKTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);	/* config.geo makes its TOC file there */
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/loopback.geo", loopback_geode, loopback_geode_size);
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
    InitFileWriteStringSection("socket", "domains", "loopback");
    InitFileWriteInteger("socket", "driverCloseDelay", 1);
    InitFileWriteString("loopback", "driver", "loopback.geo");
    InitFileWriteInteger("loopback", "driverType", 0);
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    {
	/* a load request in the ini file: the library reads it when it
	 * starts (port 6100 of the data driver's space) */
	static const unsigned char hdr[12] = {
	    0xd4, 0x17, 12, 0, 0, 0, 0, 0, 10, 0, 1, 0 };
	unsigned char hb[12], disk[64], probe[1];
	word dsize = 0;
	TCHAR dir[260];
	DiskHandle dh = FileGetCurrentPath(dir, sizeof(dir));
	char str[400], *q = str;
	static const char nib[] = "0123456789ABCDEF";
	int k;

	memcpy(hb, hdr, 12);
	DiskSave(dh, probe, &dsize);
	CHECK(dsize > 0 && dsize <= sizeof(disk));
	DiskSave(dh, disk, &dsize);
	hb[6] = (unsigned char) (2 * dsize);
	hb[7] = (unsigned char) ((2 * dsize) >> 8);
	for (k = 0; k < 12; k++) {
	    *q++ = nib[hb[k] >> 4];
	    *q++ = nib[hb[k] & 15];
	}
	for (k = 0; k < dsize; k++) {
	    *q++ = nib[disk[k] >> 4];
	    *q++ = nib[disk[k] & 15];
	}
	strcpy(q, "NOSUCH.GEO");
	InitFileWriteStringSection("socket", "LoadOnMsg", str);
	InitFileCommit();
    }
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
    {
	char b[16];
	SPort rp = { 6100, 12 };

	CHECK(F(CheckListenFn, E_CHECKLISTEN)(rp, b, sizeof(b)) == 0 &&
	      Err() == SE_LISTEN_QUEUE_EMPTY);
    }
    for (pass = 0; pass < 2; pass++) {
	/* 0: a data driver (16 bit ports), 1: a link driver after the
	 * data driver was closed (driverCloseDelay: a second) */
	manuf = pass ? 0 : 12;	/* MANUFACTURER_ID_SOCKET_16BIT_PORT */
	printf("pass %d: %s driver\n", pass, pass ? "link" : "data");
	Datagrams();
	Streams(SDT_STREAM, 5000);
	Streams(SDT_SEQ_PACKET, 5010);
	StreamErrors(5020);
	Info();
	LoadOnMsg(pass);
	TimerSleep(60 * 3);
	InitFileWriteInteger("loopback", "driverType", 1);
    }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
