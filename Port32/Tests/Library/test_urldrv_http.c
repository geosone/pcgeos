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
#include <graphics.h>
#include <vm.h>
#include <hugearr.h>
/* math.h of the 16-bit headers declares cabs another way than gcc */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wbuiltin-declaration-mismatch"
#include <htmldrv.h>
#pragma GCC diagnostic pop

#ifdef __DJGPP__
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char socket_geode[], netutils_geode[], tcpip_geode[],
    resolver_geode[], accpnt_geode[], ansic_geode[], math_geode[],
    ui_geode[], config_geode[], color_geode[], styles_geode[], ruler_geode[],
    text_geode[], cookies_geode[], wmg3http_geode[], ssl_geode[],
    lnkdrv_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, styles_geode_size, ruler_geode_size, text_geode_size,
    cookies_geode_size, wmg3http_geode_size, lnkdrv_geode_size,
    ssl_geode_size;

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


/* ----- the https server: the TLS 1.0 server of Common/ssl_tls_server.h ----- */
typedef unsigned char u8;
static GeodeHandle sslLib;
static void *TlsEntry(int n)
{
    return ProcGetLibraryEntry(sslLib, n);
}

static int TlsRecv(word s, u8 *p, int n)
{
    int got = 0, r;

    while (got < n) {
	r = F(RecvFn, E_RECV)(s, p + got, n - got, 1800, 0, NULL);
	if (r <= 0)
	    return -1;
	got += r;
    }
    return got;
}

static int TlsSend(word s, const u8 *p, int n)
{
    return F(SendFn, E_SEND)(s, p, n, 0, NULL) == 0 ? n : -1;
}

#include "../Data/Ssl/ssltest_key.h"
#include "../Common/ssl_tls_server.h"

/* the file the server sends, and what it saw */
#define DATA_SIZE	300
static unsigned char dataFile[DATA_SIZE];
static char requests[600];		/* the request lines, one per request */
static char cookieSeen[200];		/* the Cookie header of /second */
static volatile int serverDone, stopServer, connections;

static void SendStr(word sock, const char *s)
{
    F(SendFn, E_SEND)(sock, s, strlen(s), 0, NULL);
}

/* a line of the connection (without the end of line); -1: closed */
static char glBuf[1024];
static int glHave;

static int GetLine(word sock, char *line, int size)
{
    int i;

    for (;;) {
	for (i = 0; i < glHave; i++)
	    if (glBuf[i] == '\n') {
		int n = i;

		if (n && glBuf[n - 1] == '\r')
		    n--;
		if (n >= size)
		    n = size - 1;
		memcpy(line, glBuf, n);
		line[n] = 0;
		memmove(glBuf, glBuf + i + 1, glHave - i - 1);
		glHave -= i + 1;
		return n;
	    }
	i = F(RecvFn, E_RECV)(sock, glBuf + glHave, sizeof(glBuf) - glHave,
			      1800, 0, NULL);
	if (i <= 0)
	    return -1;
	glHave += i;
    }
}

static void Respond(word c, const char *status, const char *extra,
		    const void *body, int len)
{
    char head[400];

    sprintf(head, "HTTP/1.0 %s\r\n%sContent-Length: %d\r\n"
	    "Connection: close\r\n\r\n", status, extra, len);
    SendStr(c, head);
    if (len)
	F(SendFn, E_SEND)(c, body, len, 0, NULL);
}

static word ServerThread(word arg)
{
    word l, c;
    char line[300], path[100];
    int n;

    (void) arg;
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    F(BindFn, E_BIND)(l, Port(8080), 0);
    F(ListenFn, E_LISTEN)(l, 1);
  for (;;) {
    c = F(AcceptFn, E_ACCEPT)(l, 200);
    if (!c) {
	if (stopServer)
	    break;
	continue;
    }
    glHave = 0;
    connections++;
    path[0] = 0;
    /* the request: the lines up to the empty one */
    n = GetLine(c, line, sizeof(line));
    if (n > 0) {
	if (strlen(requests) + n + 2 < sizeof(requests)) {
	    strcat(requests, line);
	    strcat(requests, "|");
	}
	if (!strncmp(line, "GET ", 4)) {
	    char *e = strchr(line + 4, ' ');

	    if (e)
		*e = 0;
	    strncpy(path, line + 4, sizeof(path) - 1);
	}
    }
    while ((n = GetLine(c, line, sizeof(line))) > 0)
	if (!strncmp(line, "Cookie:", 7) && !strcmp(path, "/second"))
	    strncpy(cookieSeen, line, sizeof(cookieSeen) - 1);
    if (!strcmp(path, "/hello"))
	Respond(c, "200 OK", "Content-Type: text/plain\r\n"
		"Set-Cookie: sid=xyz789; path=/\r\n", dataFile, DATA_SIZE);
    else if (!strcmp(path, "/second"))
	Respond(c, "200 OK", "Content-Type: text/plain\r\n", "second page", 11);
    else if (!strcmp(path, "/chunked")) {
	SendStr(c, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n"
		   "Transfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
		   "5\r\nhello\r\n7\r\n, world\r\n0\r\n\r\n");
    } else if (!strcmp(path, "/moved"))
	Respond(c, "302 Found", "Location: http://127.0.0.1:8080/second\r\n",
		"", 0);
    else
	Respond(c, "404 Not Found", "Content-Type: text/html\r\n",
		"<html>no such page</html>", 25);
    F(CloseFn, E_CLOSE)(c);
  }
    F(CloseFn, E_CLOSE)(l);
    serverDone = 1;
    return 0;
}


static volatile int sslServerDone, sslConnections;
static char sslRequest[200];		/* the request line the server decrypted */
static int sslError = -1;		/* the handshake's result of the last connection */

static word SslServerThread(word arg)
{
    word l, c;
    u8 rec[1024];
    int type, n;
    void *rsa;
    u8 *kp = (u8 *) sslTestKey;
    static TlsConn t;

    (void) arg;
    TlsHashInit();
    rsa = ((TlsD2iFn) TlsEntry(TE_D2I_RSAPRIVATEKEY))(NULL, &kp,
						      sizeof(sslTestKey));
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    F(BindFn, E_BIND)(l, Port(8443), 0);
    F(ListenFn, E_LISTEN)(l, 1);
    for (;;) {
	c = F(AcceptFn, E_ACCEPT)(l, 200);
	if (!c) {
	    if (stopServer)
		break;
	    continue;
	}
	sslConnections++;
	memset(&t, 0, sizeof(t));
	sslError = TlsServerHandshake(&t, c, rsa);
	if (!sslError) {
	    n = TlsReadRecord(&t, c, &type, rec, sizeof(rec) - 1);
	    if (n > 0 && type == 23) {
		static const char ans[] =
		    "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n"
		    "Content-Length: 11\r\nConnection: close\r\n\r\n"
		    "secure page";
		char *e;

		rec[n] = 0;
		e = strchr((char *) rec, '\r');
		if (e)
		    *e = 0;
		strncpy(sslRequest, (char *) rec, sizeof(sslRequest) - 1);
		TlsSendRecord(&t, c, 23, (const u8 *) ans, sizeof(ans) - 1);
	    }
	}
	F(CloseFn, E_CLOSE)(c);
    }
    F(CloseFn, E_CLOSE)(l);
    ((TlsFreeFn) TlsEntry(TE_RSA_FREE))(rsa);
    sslServerDone = 1;
    return 0;
}

/* ----- the client: the driver's entries (htmldrv.h) ----- */

typedef word MainFn(unsigned, unsigned);
typedef char *InfoFn(char *);
static void *drv[4];

/* a request block: an LMem heap with the URL and the file name */
typedef struct {
    MemHandle	mem;
    word	url, file;
} Req;

static void NewReq(Req *r, const char *url, const char *file)
{
    URLRequestBlock *b;
    ChunkHandle c;

    r->mem = MemAllocLMem(LMEM_TYPE_GENERAL, sizeof(URLRequestBlock));
    b = MemLock(r->mem);
    memset((char *) b + sizeof(LMemBlockHeader), 0,
	   sizeof(URLRequestBlock) - sizeof(LMemBlockHeader));
    c = LMemAlloc(r->mem, strlen(url) + 1);
    strcpy(LMemDerefHandles(r->mem, c), url);
    b = MemDeref(r->mem);
    b->URB_url = c;
    c = LMemAlloc(r->mem, strlen(file) + 1);
    strcpy(LMemDerefHandles(r->mem, c), file);
    b = MemDeref(r->mem);
    b->URB_file = c;
    b->URB_laterDate = URL_TIME_UNKNOWN;
    MemUnlock(r->mem);
}

/* the text of the HTML message (a block of its own, the chunk part 0) */
static const char *MsgText(URLRequestBlock *b)
{
    if (!b->URB_message)
	return "-";
    return MemLock(OptrToHandle(b->URB_message));
}

static word Run(Req *r)
{
    return ((MainFn *) drv[URL_ENTRY_MAIN])(r->mem, 0);
}

static void ReadFile(const char *name, unsigned char *buf, int size, int *got)
{
    char path[300];
    FILE *f;

    sprintf(path, "%s%cDOCUMENT%c%s", top, sep, sep, name);
    f = fopen(path, "rb");
    *got = 0;
    if (!f)
	return;
    *got = (int) fread(buf, 1, size, f);
    fclose(f);
}

static volatile int clientDone;

/* the browser's thread: the driver runs on a stack of a thread of its own */
static word ClientThread(word arg)
{
    Req r;
    URLRequestBlock *b;
    static unsigned char got[2000];
    int n;
    word ret;
    char *info;
    static char infoBuf[URL_INFO_MAXBUF];

    (void) arg;
    FileSetStandardPath(SP_DOCUMENT);

    /* the schemes the driver handles: HTTP and HTTPS (the ssl library) */
    info = ((InfoFn *) drv[URL_ENTRY_INFO])(infoBuf);
    CHECK(info == infoBuf && strcmp(info, "HTTP") == 0 &&
	  strcmp(info + 5, "HTTPS") == 0 && info[11] == 0);

    /* a page: the body, the cookie of the server kept */
    NewReq(&r, "http://127.0.0.1:8080/hello", "h1.txt");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("hello: ret %x message '%s'\n", ret, MsgText(b));
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    MemUnlock(r.mem);
    ReadFile("h1.txt", got, sizeof(got), &n);
    CHECK(n == DATA_SIZE && memcmp(got, dataFile, DATA_SIZE) == 0);
    MemFree(r.mem);

    /* the next request of the host carries the cookie */
    NewReq(&r, "http://127.0.0.1:8080/second", "h2.txt");
    ret = Run(&r);
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    ReadFile("h2.txt", got, sizeof(got) - 1, &n);
    got[n] = 0;
    printf("second: '%s', the server saw '%s'\n", got, cookieSeen);
    CHECK(strcmp((char *) got, "second page") == 0);
    CHECK(strstr(cookieSeen, "sid=xyz789") != NULL);
    MemFree(r.mem);

    /* a chunked body */
    NewReq(&r, "http://127.0.0.1:8080/chunked", "h3.txt");
    ret = Run(&r);
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    ReadFile("h3.txt", got, sizeof(got) - 1, &n);
    got[n] = 0;
    printf("chunked: '%s'\n", got);
    CHECK(strcmp((char *) got, "hello, world") == 0);
    MemFree(r.mem);

    /* a redirect: the new URL */
    NewReq(&r, "http://127.0.0.1:8080/moved", "h4.txt");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("moved: ret %x url '%s'\n", ret,
	   (char *) LMemDerefHandles(r.mem, b->URB_url));
    CHECK(URLRequestGetRet(ret) == URL_RET_URL_REDIR);
    CHECK(strcmp((char *) LMemDerefHandles(r.mem, b->URB_url),
		 "http://127.0.0.1:8080/second") == 0);
    MemUnlock(r.mem);
    MemFree(r.mem);

    /* a page that is not there: the server's own page */
    NewReq(&r, "http://127.0.0.1:8080/missing", "h5.txt");
    ret = Run(&r);
    printf("missing: ret %x\n", ret);
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    ReadFile("h5.txt", got, sizeof(got) - 1, &n);
    got[n] = 0;
    CHECK(strstr((char *) got, "no such page") != NULL);
    MemFree(r.mem);

    /* https: the TLS handshake of the ssl library with the server of the
     * test (RC4_128_MD5), the request and the page over the encrypted
     * connection */
    NewReq(&r, "https://127.0.0.1:8443/secure", "s1.txt");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("https: ret %x message '%s'\n", ret, MsgText(b));
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    MemUnlock(r.mem);
    ReadFile("s1.txt", got, sizeof(got) - 1, &n);
    got[n] = 0;
    printf("https: '%s', the server saw '%s' (handshake %d)\n", got,
	   sslRequest, sslError);
    CHECK(strcmp((char *) got, "secure page") == 0);
    CHECK(sslError == 0 && sslConnections == 1);
    CHECK(strncmp(sslRequest, "GET /secure HTTP/1.", 19) == 0);
    MemFree(r.mem);

    /* no server: a message */
    NewReq(&r, "http://127.0.0.1:8081/x", "x.txt");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("refused: ret %x message '%s'\n", ret, MsgText(b));
    CHECK(URLRequestGetRet(ret) == URL_RET_MESSAGE && b->URB_message != 0);
    MemUnlock(r.mem);
    MemFree(r.mem);

    clientDone = 1;
    return 0;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, drvh;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __DJGPP__
    dup2(1, 2);			/* the log of the kernel (stderr) into the output */
#endif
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
    strcat(top, "URLDHTOP");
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
    Put("SYSTEM/styles.geo", styles_geode, styles_geode_size);
    Put("SYSTEM/ruler.geo", ruler_geode, ruler_geode_size);
    Put("SYSTEM/text.geo", text_geode, text_geode_size);
    Put("SYSTEM/cookies.geo", cookies_geode, cookies_geode_size);
    Put("SYSTEM/wmg3http.geo", wmg3http_geode, wmg3http_geode_size);
    Put("SYSTEM/ssl.geo", ssl_geode, ssl_geode_size);
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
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
    for (i = 0; i < DATA_SIZE; i++)
	dataFile[i] = (unsigned char) (i * 3 + 7);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    TimerSleep(60);

    sslLib = GeodeUseLibrary("ssl.geo", 0, 0, &e);
    CHECK(sslLib != 0);
    if (!sslLib) {
	printf("ssl.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, SslServerThread, 16384,
		       GeodeGetProcessHandle()) != 0);
    drvh = GeodeUseLibrary("wmg3http.geo", 0, 0, &e);
    CHECK(drvh != 0);
    if (!drvh) {
	printf("wmg3http.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < 4; i++)
	drv[i] = ProcGetLibraryEntry(drvh, i);
    CHECK(drv[0] && drv[1] && drv[2] && drv[3]);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ClientThread, 60000,
		       GeodeGetProcessHandle()) != 0);
    for (i = 0; i < 3000 && !clientDone; i++)
	TimerSleep(10);
    CHECK(clientDone);
    printf("server saw: %s (%d connections)\n", requests, connections);
    CHECK(connections >= 5);
    stopServer = 1;
    for (i = 0; i < 100 && !serverDone; i++)
	TimerSleep(10);
    CHECK(serverDone);
    for (i = 0; i < 100 && !sslServerDone; i++)
	TimerSleep(10);
    CHECK(sslServerDone);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
