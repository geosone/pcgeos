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
    ui_geode[], config_geode[], color_geode[], styles_geode[], ruler_geode[], text_geode[], extgraph_geode[],
    html4par_geode[], wmg3ftp_geode[], lnkdrv_geode[];
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
    color_geode_size, styles_geode_size, ruler_geode_size, text_geode_size, extgraph_geode_size,
    html4par_geode_size, wmg3ftp_geode_size, lnkdrv_geode_size;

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

/* the file the server sends, and what it received */
#define DATA_SIZE	300
static unsigned char dataFile[DATA_SIZE];
static unsigned char upFile[400];
static int upSize;
static char verbs[400];
static volatile int serverDone, stopServer, connections;
static int renamed, deleted, madeDir;

static void SendStr(word sock, const char *s)
{
    F(SendFn, E_SEND)(sock, s, strlen(s), 0, NULL);
}

/* a line of the control connection (without the end of line); -1: closed */
static char glBuf[512];
static int glHave;

static int GetLine(word sock, char *line, int size)
{
#define buf glBuf
#define have glHave
    int i;

    for (;;) {
	for (i = 0; i < have; i++)
	    if (buf[i] == '\n') {
		int n = i;

		if (n && buf[n - 1] == '\r')
		    n--;
		if (n >= size)
		    n = size - 1;
		memcpy(line, buf, n);
		line[n] = 0;
		memmove(buf, buf + i + 1, have - i - 1);
		have -= i + 1;
		return n;
	    }
	i = F(RecvFn, E_RECV)(sock, buf + have, sizeof(buf) - have, 1800, 0,
			      NULL);
	if (i <= 0)
	    return -1;
	have += i;
    }
#undef buf
#undef have
}

/* the passive listener: the client connects to it */
static word pasvListen;

/* the data connection: to the client's PORT (the server connects), or
 * from the client to the passive listener (the server accepts) */
static word pasvListen;
static volatile word pasvSock, pasvWaiting;

/* the client's connect waits for the accept, so the server accepts at
 * once, on a thread of its own, and the transfer takes the socket */
static word PasvAcceptThread(word arg)
{
    (void) arg;
    pasvSock = F(AcceptFn, E_ACCEPT)(pasvListen, 1200);
    pasvWaiting = 0;
    return 0;
}

static word DataConnect(const char *arg)
{
    /* passive: the client connects to the listener */
    if (pasvListen) {
	word s;
	int k;

	for (k = 0; k < 1200 && pasvWaiting; k++)
	    TimerSleep(1);
	s = pasvSock;
	F(CloseFn, E_CLOSE)(pasvListen);
	pasvListen = 0;
	pasvSock = 0;
	return s;
    }
    if (pasvListen) {
	word s = F(AcceptFn, E_ACCEPT)(pasvListen, 600);

	F(CloseFn, E_CLOSE)(pasvListen);
	pasvListen = 0;
	return s;
    }
    unsigned a, b, c, d, p1, p2;
    char host[32];
    FullAddr to;
    word s;

    if (sscanf(arg, "%u,%u,%u,%u,%u,%u", &a, &b, &c, &d, &p1, &p2) != 6)
	return 0;
    sprintf(host, "%u.%u.%u.%u", a, b, c, d);
    HostAddr(&to, host, (word) (p1 * 256 + p2));
    s = F(CreateFn, E_CREATE)(SDT_STREAM);
    if (F(ConnectFn, E_CONNECT)(s, &to.a, 600) != SE_NORMAL) {
	F(CloseFn, E_CLOSE)(s);
	return 0;
    }
    return s;
}

static word ServerThread(word arg)
{
    word l, c, d;
    char line[200], portArg[64] = "", *sp, *cmd;
    int n, i;

    (void) arg;
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    F(BindFn, E_BIND)(l, Port(2121), 0);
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
    SendStr(c, "220 test ftp server ready\r\n");
    while ((n = GetLine(c, line, sizeof(line))) >= 0) {
	cmd = line;
	sp = strchr(line, ' ');
	if (sp)
	    *sp++ = 0;
	else
	    sp = line + n;
	if (strlen(verbs) + strlen(cmd) + 2 < sizeof(verbs)) {
	    strcat(verbs, cmd);
	    strcat(verbs, " ");
	}
	if (!strcmp(cmd, "USER"))
	    SendStr(c, "331 password please\r\n");
	else if (!strcmp(cmd, "PASS"))
	    SendStr(c, "230 logged in\r\n");
	else if (!strcmp(cmd, "TYPE"))
	    SendStr(c, "200 type set\r\n");
	else if (!strcmp(cmd, "PWD") || !strcmp(cmd, "XPWD"))
	    SendStr(c, "257 \"/\" is the current directory\r\n");
	else if (!strcmp(cmd, "CWD"))
	    SendStr(c, "250 directory changed\r\n");
	else if (!strcmp(cmd, "MKD")) {
	    madeDir = 1;
	    SendStr(c, "257 \"newdir\" created\r\n");
	} else if (!strcmp(cmd, "PASV")) {
	    pasvListen = F(CreateFn, E_CREATE)(SDT_STREAM);
	    F(BindFn, E_BIND)(pasvListen, Port(2200), 0);
	    F(ListenFn, E_LISTEN)(pasvListen, 1);
	    pasvWaiting = 1;
	    pasvSock = 0;
	    ThreadCreate(PRIORITY_STANDARD, 0, PasvAcceptThread, 8192,
			 GeodeGetProcessHandle());
	    SendStr(c, "227 Entering Passive Mode (127,0,0,1,8,152)\r\n");
	} else if (!strcmp(cmd, "PORT")) {
	    strncpy(portArg, sp, sizeof(portArg) - 1);
	    SendStr(c, "200 port ok\r\n");
	} else if (!strcmp(cmd, "RETR") || !strcmp(cmd, "LIST") ||
		   !strcmp(cmd, "NLST")) {
	    if (!strcmp(cmd, "RETR") && strcmp(sp, "data.bin") &&
		strcmp(sp, "/data.bin")) {
		/* a directory is no file: the client lists it instead */
		SendStr(c, "550 not a plain file\r\n");
		continue;
	    }
	    d = DataConnect(portArg);
	    if (!d) {
		SendStr(c, "425 cannot open data connection\r\n");
		continue;
	    }
	    SendStr(c, !strcmp(cmd, "RETR") ?
		       "150 Opening BINARY mode data connection (300 bytes)\r\n" :
		       "150 opening data connection\r\n");
	    if (!strcmp(cmd, "RETR"))
		F(SendFn, E_SEND)(d, dataFile, DATA_SIZE, 0, NULL);
	    else
		SendStr(d, "-rw-r--r-- 1 u g 300 Jan  1 00:00 data.bin\r\n"
			   "drwxr-xr-x 2 u g 0 Jan  1 00:00 newdir\r\n");
	    F(CloseFn, E_CLOSE)(d);
	    SendStr(c, "226 transfer complete\r\n");
	} else if (!strcmp(cmd, "STOR")) {
	    d = DataConnect(portArg);
	    if (!d) {
		SendStr(c, "425 cannot open data connection\r\n");
		continue;
	    }
	    SendStr(c, "150 ok to send data\r\n");
	    upSize = 0;
	    for (;;) {
		i = F(RecvFn, E_RECV)(d, upFile + upSize,
				      sizeof(upFile) - upSize, 600, 0, NULL);
		if (i <= 0)
		    break;
		upSize += i;
	    }
	    F(CloseFn, E_CLOSE)(d);
	    SendStr(c, "226 transfer complete\r\n");
	} else if (!strcmp(cmd, "RNFR"))
	    SendStr(c, "350 ready for RNTO\r\n");
	else if (!strcmp(cmd, "RNTO")) {
	    renamed = 1;
	    SendStr(c, "250 renamed\r\n");
	} else if (!strcmp(cmd, "DELE")) {
	    deleted = 1;
	    SendStr(c, "250 deleted\r\n");
	} else if (!strcmp(cmd, "QUIT")) {
	    SendStr(c, "221 goodbye\r\n");
	    break;
	} else
	    SendStr(c, "502 not implemented\r\n");
    }
    F(CloseFn, E_CLOSE)(c);
  }
    F(CloseFn, E_CLOSE)(l);
    serverDone = 1;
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

    /* the schemes the driver handles */
    info = ((InfoFn *) drv[URL_ENTRY_INFO])(infoBuf);
    CHECK(info == infoBuf && strcmp(info, "FTP") == 0 && info[4] == 0);

    /* a file */
    NewReq(&r, "ftp://127.0.0.1:2121/data.bin", "dl.bin");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("ret %x message '%s' mime chunk %u\n", ret, MsgText(b),
	   b->URB_mimeType);
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    CHECK(b->URB_message == 0);
    CHECK(b->URB_mimeType != 0);
    MemUnlock(r.mem);
    ReadFile("dl.bin", got, sizeof(got), &n);
    CHECK(n == DATA_SIZE && memcmp(got, dataFile, DATA_SIZE) == 0);
    MemFree(r.mem);

    /* a directory: the listing as HTML */
    NewReq(&r, "ftp://127.0.0.1:2121/", "list.htm");
    ret = Run(&r);
    b = MemLock(r.mem);
    printf("list: ret %x mime '%s'\n", ret,
	   b->URB_mimeType ? (char *) LMemDerefHandles(r.mem, b->URB_mimeType) : "-");
    CHECK(URLRequestGetRet(ret) == URL_RET_FILE);
    MemUnlock(r.mem);
    ReadFile("list.htm", got, sizeof(got) - 1, &n);
    got[n] = 0;
    CHECK(n > 0 && strstr((char *) got, "data.bin") && strstr((char *) got, "newdir"));
    MemFree(r.mem);

    /* no server: a message */
    NewReq(&r, "ftp://127.0.0.1:2122/x.bin", "x.bin");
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
    strcat(top, "URLDFTOP");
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
    Put("SYSTEM/extgraph.geo", extgraph_geode, extgraph_geode_size);
    Put("SYSTEM/html4par.geo", html4par_geode, html4par_geode_size);
    Put("SYSTEM/wmg3ftp.geo", wmg3ftp_geode, wmg3ftp_geode_size);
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

    drvh = GeodeUseLibrary("wmg3ftp.geo", 0, 0, &e);
    CHECK(drvh != 0);
    if (!drvh) {
	printf("wmg3ftp.geo: GeodeLoadError %d\n", (int) e);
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
    printf("server saw: %s (%d connections)\n", verbs, connections);
    CHECK(connections >= 2);
    stopServer = 1;
    for (i = 0; i < 100 && !serverDone; i++)
	TimerSleep(10);
    CHECK(serverDone);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
