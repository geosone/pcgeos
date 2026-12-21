/*
 * test_ssltls.c -- the TLS client of the SSL library (Library/SSL, ssl.lib,
 * SSLeay 0.9.0b) against the TLS 1.0 server of Common/ssl_tls_server.h,
 * over the loopback domain of the socket library: the handshake (SSL 2
 * compatible hello, RC4_128_MD5, RSA key exchange, the Finished messages
 * checked on both sides) and an HTTP request over the encrypted
 * connection.  Port32/ABI.md 13el.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <driver.h>
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <thread.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../Data/Ssl/ssltest_key.h"

extern const unsigned char ssl_geode[], socket_geode[], netutils_geode[],
			   loopback_geode[], ansic_geode[], math_geode[],
			   ui_geode[], config_geode[], color_geode[];
extern const unsigned long ssl_geode_size, socket_geode_size,
			   netutils_geode_size, loopback_geode_size,
			   ansic_geode_size, math_geode_size, ui_geode_size,
			   config_geode_size, color_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

typedef unsigned char u8;
typedef unsigned short word;
static char top[260], sep = '/';

static GeodeHandle ssl, sock;
static void *TlsEntry(int n)
{
    return ProcGetLibraryEntry(ssl, n);
}

/* the sockets (the entries of the socket library, as in test_socket.c) */
typedef struct {
    word	port, manuf;
    word	domainSize;
    char	*domain;
    word	addressSize;
} SAddr;
typedef struct { word port, manuf; } SPort;
enum { E_SCREATE = 1, E_SBIND, E_SCONNECT = 6, E_SLISTEN, E_SACCEPT = 9,
       E_SSEND = 12, E_SRECV, E_SCLOSE = 15 };
#define SDT_STREAM	2
#define PORT		6443
#define MANUF		12		/* MANUFACTURER_ID_SOCKET_16BIT_PORT */
static void *fn[16];
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int ListenFn(word, int);
typedef unsigned short AcceptFn(word, int);
typedef int ConnectSFn(word, SAddr *, int);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
#define F(type, n)	((type *) fn[n])

static int TlsRecv(word s, u8 *p, int n)
{
    int got = 0, r;

    while (got < n) {
	r = F(RecvFn, E_SRECV)(s, p + got, n - got, 600, 0, NULL);
	if (r <= 0)
	    return -1;
	got += r;
    }
    return got;
}

static int TlsSend(word s, const u8 *p, int n)
{
    return F(SendFn, E_SSEND)(s, p, n, 0, NULL) == 0 ? n : -1;
}

#include "../Common/ssl_tls_server.h"

static struct {
    volatile int done;
    TlsConn t;
    int appOk, requestLen;
    u8 request[100];
} srv;

static word ServerThread(word arg)
{
    word l, a;
    u8 rec[1024];
    int type, n;
    void *rsa = NULL;
    u8 *kp = (u8 *) sslTestKey;
    SPort sp = { PORT, MANUF };

    (void) arg;
    TlsHashInit();
    l = F(CreateFn, E_SCREATE)(SDT_STREAM);
    if (F(BindFn, E_SBIND)(l, sp, 0) != 0 || F(ListenFn, E_SLISTEN)(l, 2)) {
	srv.t.error = 1;
	srv.done = 1;
	return 0;
    }
    srv.done = -1;			/* listening */
    a = F(AcceptFn, E_SACCEPT)(l, 1200);
    if (!a) {
	srv.t.error = 2;
	srv.done = 1;
	return 0;
    }
    rsa = ((TlsD2iFn) TlsEntry(TE_D2I_RSAPRIVATEKEY))(NULL, &kp,
						      sizeof(sslTestKey));
    if (TlsServerHandshake(&srv.t, a, rsa) == 0) {
	/* the application data: a request, the answer */
	n = TlsReadRecord(&srv.t, a, &type, rec, sizeof(rec));
	if (n > 0 && type == 23) {
	    static const char ans[] =
		"HTTP/1.0 200 OK\r\nContent-Length: 11\r\n\r\nhello world";

	    srv.requestLen = n < (int) sizeof(srv.request) - 1 ? n :
			     (int) sizeof(srv.request) - 1;
	    memcpy(srv.request, rec, srv.requestLen);
	    srv.request[srv.requestLen] = 0;
	    srv.appOk = !TlsSendRecord(&srv.t, a, 23, (const u8 *) ans,
				       sizeof(ans) - 1);
	    /* the client's close_notify */
	    TlsReadRecord(&srv.t, a, &type, rec, sizeof(rec));
	} else
	    srv.t.error = 16;
    }
    if (rsa)
	((TlsFreeFn) TlsEntry(TE_RSA_FREE))(rsa);
    F(CloseFn, E_SCLOSE)(a);
    F(CloseFn, E_SCLOSE)(l);
    srv.done = 1;
    return 0;
}

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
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

typedef void *(*MethodFn)(void);
typedef void *(*CtxNewFn)(void *);
typedef int (*SetFdFn)(void *, int);
typedef int (*CallFn)(void *);
typedef int (*ReadFn)(void *, void *, int);
typedef int (*WriteFn)(void *, const void *, int);
typedef void (*AlgsFn)(void);

int main(int argc, char **argv)
{
    GeodeLoadError e;
    GeodeHandle ansic, cf;
    char *slash;
    int i, n;
    word c;
    SAddr addr;
    void *ctx, *conn;
    char reply[200];
    static const char req[] = "GET /secure HTTP/1.0\r\n\r\n";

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
    strcat(top, "SSLTLS");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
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
    Put("SYSTEM/ssl.geo", ssl_geode, ssl_geode_size);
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
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    cf = GeodeUseLibrary("config.geo", 0, 0, &e);
    CHECK(cf != 0);
    sock = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(sock != 0);
    ssl = GeodeUseLibrary("ssl.geo", 0, 0, &e);
    CHECK(ssl != 0);
    if (!sock || !ssl) {
	printf("GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_SCLOSE; i++)
	fn[i] = ProcGetLibraryEntry(sock, i);
    FileSetStandardPath(SP_TOP);

    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 16384,
		       GeodeGetProcessHandle()) != 0);
    for (i = 0; i < 400 && srv.done == 0; i++)
	TimerSleep(3);
    CHECK(srv.done == -1);

    /* the client: the library over a connected socket */
    ((AlgsFn) TlsEntry(TE_ADD_ALGS))();
    ctx = ((CtxNewFn) TlsEntry(TE_CTX_NEW))(((MethodFn) TlsEntry(TE_V23))());
    CHECK(ctx != NULL);
    c = F(CreateFn, E_SCREATE)(SDT_STREAM);
    memset(&addr, 0, sizeof(addr));
    addr.port = PORT;
    addr.manuf = MANUF;
    addr.domain = (char *) "loopback";
    addr.domainSize = 9;
    CHECK(F(ConnectSFn, E_SCONNECT)(c, &addr, 600) == 0);
    conn = ((CtxNewFn) TlsEntry(TE_NEW))(ctx);
    CHECK(conn != NULL);
    CHECK(((SetFdFn) TlsEntry(TE_SET_FD))(conn, c) == 1);
    n = ((CallFn) TlsEntry(TE_CONNECT))(conn);
    printf("SSL_connect: %d\n", n);
    CHECK(n == 1);
    if (n == 1) {
	CHECK(((WriteFn) TlsEntry(TE_WRITE))(conn, req, sizeof(req) - 1) ==
	      (int) sizeof(req) - 1);
	memset(reply, 0, sizeof(reply));
	n = ((ReadFn) TlsEntry(TE_READ))(conn, reply, sizeof(reply) - 1);
	printf("read %d bytes: %.40s\n", n, reply);
	CHECK(n == 50 && !strncmp(reply, "HTTP/1.0 200 OK", 15) &&
	      !strcmp(reply + n - 11, "hello world"));
	((CallFn) TlsEntry(TE_SHUTDOWN))(conn);
    }
    for (i = 0; i < 400 && srv.done != 1; i++)
	TimerSleep(3);
    printf("server: hello %d, cipher %d, pre master %d, client finished %d, "
	   "app %d, error step %d, request \"%.24s\"\n", srv.t.seenHello,
	   srv.t.cipherOk, srv.t.preMasterOk, srv.t.clientFinishedOk,
	   srv.appOk, srv.t.error, srv.request);
    CHECK(srv.done == 1 && !srv.t.error);
    CHECK(srv.t.seenHello && srv.t.cipherOk && srv.t.preMasterOk &&
	  srv.t.clientFinishedOk && srv.appOk);
    CHECK(!strncmp((char *) srv.request, "GET /secure HTTP/1.0", 20));
    ((TlsFreeFn) TlsEntry(TE_FREE))(conn);
    F(CloseFn, E_SCLOSE)(c);
    ((TlsFreeFn) TlsEntry(TE_CTX_FREE))(ctx);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
