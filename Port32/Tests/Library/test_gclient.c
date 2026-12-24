#define _GNU_SOURCE		/* (setenv) */
/*
 * test_gclient.c -- the Gopher client (Appl/GClient, gclient.geo) started
 * as the UI starts an application ("[ui] execOnStartup = gclient") on the
 * host video driver: up with the libraries it uses (gopher, navigate,
 * socket) and its UI (the Motif specific UI builds the primary), then quit.
 * The app listens (the original's way: its thread waits in MSG_GOPHER_INITIALIZE
 * for the server): this test is the gopher server over the TCP/IP loopback,
 * connects and ends the connection before the quit; the menus are in
 * library.gopher.
 * Port32/ABI.md 13fn.
 */
#include "kernelC.h"
#include "ghal.h"
#include <driver.h>
#include <system.h>
#include <timer.h>
#include <thread.h>
#include <geosdriver.h>
#include <Internal/socketDr.h>
#include <initfile.h>
#include <sysstats.h>
#include <stdlib.h>

#include <stdio.h>
#include <string.h>

#define EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(ansic) X(math) X(streamc) X(netutils) X(socket) X(tcpip) X(resolver) X(accpnt) X(config) X(lnkdrv) X(gopher) X(navigate) X(gclient)

#define DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
EMBEDDED(DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)

#define GEODE	0x2340

static char top[260], sep = '/';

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

static volatile int srvDone, srvConnect = -1;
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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = gclient\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[socket]\r\ndomains = {\r\ntcpip\r\n}\r\ndriverCloseDelay = 1\r\n"
	"[tcpip]\r\ndriver = tcpip.geo\r\ndriverType = 0\r\n"
	"link = lnkdrv.geo\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GCWTOP");
    } else
	strcpy(top, "GCWTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    EMBEDDED(REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("gclient "));
    app = Find("gclient ");
    WAIT_FOR(Find("navigate") && Find("gopher  "));
    /* the library listens (port 3) and the app's thread waits for the
     * server in MSG_GOPHER_INITIALIZE (as it does in the original): this
     * test is the server, over the loopback of the TCP/IP driver */
    {
	GeodeHandle lib;
	int k;

	WAIT_FOR(Find("socket  "));
	lib = Find("socket  ");
	CHECK(lib != 0);
	for (k = 0; k <= E_LAST; k++)
	    fn[k] = ProcGetLibraryEntry(lib, k);
	CHECK(fn[E_REGISTER] && fn[E_CREATE] && fn[E_RECV]);
	CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 8192,
			   GeodeGetProcessHandle()) != 0);
    }
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("gclient", GA_PROCESS, 0, 0, 0, &e);
	printf("gclient not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(Find("navigate") != 0);
    CHECK(Find("gopher  ") != 0);
    CHECK(Find("socket  ") != 0);
    for (i = 0; i < 100 && srvConnect != 0; i++)
	TimerSleep(10);
    CHECK(srvConnect == 0);		/* the app listens: the server got in */
    TimerSleep(120);			/* the UI is built */
    /* the server ends the connection (the library's thread is in its receive), then quit */
    srvDone = 1;
    TimerSleep(60);
    /* quit: sent from here, the geode's code is not under the thread
     * that waits for it */
    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(app), KMSG_META_QUIT,
		 NULL, 0, NULL, 0);
    WAIT_FOR(!Find("gclient "));
    CHECK(!Find("gclient "));
    { int w_; for (w_ = 0; w_ < 6 && Find("ui      "); w_++) TimerSleep(500); }
    CHECK(!Find("ui      "));
    if (Find("ui      "))
	printf("left: navigate %d motif %d\n", Find("navigate") != 0, Find("motif   ") != 0);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
