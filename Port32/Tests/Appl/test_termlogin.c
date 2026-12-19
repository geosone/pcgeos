/*
 * test_termlogin.c -- the manual login of PPP: the PPP driver
 * (Driver/Socket/PPP) opens the line and hands it to GeoComm (Appl/Term, the
 * login application "Manual" of the [login applications] of geos.ini, its
 * token TERM) as the terminal in which the user logs in; when the provider
 * starts PPP, the driver's callback finds the frame in what GeoComm reads,
 * the login ends and PPP negotiates, authenticates and carries IP.  As
 * test_term.c GeoComm is started the way the UI starts an application, its
 * COM1 a pseudo terminal of the host; the test is the far end of the line,
 * a thread at the master as the provider (the PPP peer of ppppeer.h):
 *   - the access point asks for the login application; the socket open of
 *     the link starts the login: GeoComm shows the login prompt the far end
 *     sends, its Hang Up trigger is the login's Close;
 *   - the user name typed into GeoComm goes to the line; the far end then
 *     starts PPP: LCP, PAP, IPCP; GeoComm is done with the line (its UI
 *     back), PPP is up and a UDP datagram goes through the link and back;
 *   - a second open, ended by the client (the dialup application's
 *     disconnect) while the login runs: GeoComm told to stop, the open
 *     failed, GeoComm's UI back.
 * No real serial port or modem is touched.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include <medium.h>
#include <driver.h>
#include <geosdriver.h>
#include "ghal.h"

#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define TL_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(term) X(termtest) X(compress) \
    X(stream) X(serial) X(socket) X(netutils) X(tcpip) X(ppp) X(modem) \
    X(resolver) X(accpnt) X(config)
#define TL_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TL_EMBEDDED(TL_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char vt100_tc[];
extern const unsigned long vt100_tc_size;

/* as termtest.goc */
typedef struct {
    GeodeHandle	TMTS_process;
    word	TMTS_attached;
    word	TMTS_checks, TMTS_fails, TMTS_failLine;
    word	TMTS_failLines[32];
    word	TMTS_vals[16];
    char	TMTS_line[81];
    char	TMTS_keys[32];
} TMTState;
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

static char top[260], sep = '/';
static int master = -1;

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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

/* ---- the PPP peer (ppppeer.h) and the provider's login ---- */

static int trace;
#include "../Library/ppppeer.h"

static volatile int peerStop, peerLogin, peerPpp;
static volatile int mirrored, mirrorBytes;
static char lbuf[64];
static int lLen;

/* an IP datagram of the client goes back with the addresses swapped */
static void Mirror(const unsigned char *d, int n)
{
    unsigned char p[2200];
    int i;

    if (n > (int) sizeof(p) || n < 20)
	return;
    memcpy(p, d, n);
    for (i = 0; i < 4; i++) {
	p[12 + i] = d[16 + i];
	p[16 + i] = d[12 + i];
    }
    mirrored++;
    mirrorBytes += n;
    SendIpOut(p, n);
}

static void Flush(void)
{
    int at = 0;

    while (at < P.outLen) {
	ssize_t n = write(master, P.out + at, P.outLen - at);

	if (n > 0)
	    at += (int) n;
	else
	    TimerSleep(1);
    }
    P.outLen = 0;
}

static void Say(const char *s)
{
    size_t n = strlen(s);

    CHECK(write(master, s, n) == (ssize_t) n);
}

/*
 * the provider: until the user name and its return are in, what the
 * line brings is the user's typing (the XON GeoComm sends first among
 * it); then a greeting and PPP: the peer's configure request, which the
 * client answers once the login is done
 */
static word PeerThread(word arg)
{
    unsigned char buf[512];
    int resend = 0;

    (void) arg;
    while (!peerStop) {
	ssize_t n = read(master, buf, sizeof(buf));

	if (n > 0 && peerLogin) {
	    int i;

	    for (i = 0; i < n && lLen < (int) sizeof(lbuf) - 1; i++)
		lbuf[lLen++] = (char) buf[i];
	    lbuf[lLen] = 0;
	    if (strstr(lbuf, "bob\r")) {
		peerLogin = 0;
		Say("\r\nWelcome, bob.\r\nstarting PPP\r\n");
		memset(&P, 0, sizeof(P));
		P.auth = PROTO_PAP;
		P.user = "alice";
		P.secret = "wonderland";
		SendLcpReq();
		Flush();
		peerPpp = 1;
		resend = 0;
	    }
	} else if (n > 0 && peerPpp) {
	    PeerFeed(buf, (int) n);
	    Flush();
	} else {
	    /* the peer's request again, as its restart timer does, until the
	     * client has acked it */
	    if (peerPpp && P.lcpSentReq && !P.lcpPeerAcked && ++resend >= 100) {
		resend = 0;
		SendLcpReq();
		Flush();
	    }
	    TimerSleep(1);
	}
    }
    return 0;
}

/* ---- the sockets (as test_pppsock.c) ---- */

typedef struct {
    word	port, manuf;
    word	domainSize;
    char	*domain;
    word	addressSize;
} SAddr;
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
#define SSF_ADDRESS	0x8000
#define SE_NORMAL	0
#define MANUF_16BIT	12

typedef struct { word port, manuf; } SPort;
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
typedef int OpenFn(SAddr *, int);
typedef int CloseMediumFn(const char *, MediumAndUnit *, int);
#define F(type, n)	((type *) fn[n])

static SPort Port(word n)
{
    SPort p;

    p.port = n;
    p.manuf = MANUF_16BIT;
    return p;
}

static word accpnt;

static void HostAddr(FullAddr *a, const char *host, word port)
{
    unsigned v[4] = { 0, 0, 0, 0 };

    sscanf(host, "%u.%u.%u.%u", &v[0], &v[1], &v[2], &v[3]);
    memset(a, 0, sizeof(*a));
    a->a.port = port;
    a->a.manuf = MANUF_16BIT;
    a->a.domain = "tcpip";
    a->a.domainSize = 6;
    a->bytes[0] = 3;
    a->bytes[1] = 0;
    a->bytes[2] = 1;			/* LT_ID */
    a->bytes[3] = (unsigned char) accpnt;
    a->bytes[4] = (unsigned char) (accpnt >> 8);
    a->bytes[5] = (unsigned char) v[0];
    a->bytes[6] = (unsigned char) v[1];
    a->bytes[7] = (unsigned char) v[2];
    a->bytes[8] = (unsigned char) v[3];
    a->a.addressSize = 9;
}

static void Udp(void)
{
    word a, b;
    FullAddr to;
    char buf[400];
    int n;

    a = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    b = F(CreateFn, E_CREATE)(SDT_DATAGRAM);
    CHECK(a && b && a != b);
    CHECK(F(BindFn, E_BIND)(b, Port(2000), 0) == SE_NORMAL);
    HostAddr(&to, "10.0.0.1", 2000);
    n = F(SendFn, E_SEND)(a, "hello", 5, SSF_ADDRESS, &to.a);
    CHECK(n == SE_NORMAL);
    n = F(RecvFn, E_RECV)(b, buf, sizeof(buf), 600, 0, NULL);
    CHECK(n == 5 && !memcmp(buf, "hello", 5));
    printf("   udp: mirrored %d frames\n", mirrored);
    CHECK(F(CloseFn, E_CLOSE)(a) == SE_NORMAL);
    CHECK(F(CloseFn, E_CLOSE)(b) == SE_NORMAL);
}

/* the open of the link, in a thread (it waits for the login) */
static struct {
    FullAddr	addr;
    volatile int result, done;
} op;

static word OpenThread(word arg)
{
    (void) arg;
    op.result = F(OpenFn, E_OPENMEDIUM)(&op.addr.a, 1800);
    op.done = 1;
    return 0;
}

static void StartOpen(void)
{
    HostAddr(&op.addr, "10.0.0.1", 1);
    op.done = 0;
    op.result = -1;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, OpenThread, 8192,
		       GeodeGetProcessHandle()) != 0);
}

/* CInclude/Internal/ppp.h */
#define PPP_ID_FORCE_DISCONNECT	0x400a
static GeodeHandle pppDr;

static void ForceDisconnect(void)
{
    DriverRegs r;

    if (!pppDr) {
	GeodeLoadError le;

	FilePushDir();
	FileSetCurrentPath(SP_SYSTEM, "socket");
	pppDr = GeodeUseDriver("ppp.geo", 7, 2, &le);
	FilePopDir();
    }
    CHECK(pppDr != 0);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(GeodeInfoDriver(pppDr), PPP_ID_FORCE_DISCONNECT, &r));
}

int main(int argc, char **argv)
{
    char ini[2400], name[128], *slash;
    GeodeLoadError e;
    GeodeHandle lib, drv, ap, ansic;
    TMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    struct termios t;
    int slave, i;
    MediumAndUnit mau;
    typedef word CreateAp(word, int);
    typedef unsigned char SetStr(word, const char *, const char *);
    typedef unsigned char SetInt(word, const char *, int);
    typedef void CommitFn(void);

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    if (openpty(&master, &slave, name, NULL, NULL) != 0) {
	printf("FAIL: no pseudo terminal (%s)\n", strerror(errno));
	return 1;
    }
    CHECK(tcgetattr(slave, &t) == 0);
    cfmakeraw(&t);
    CHECK(tcsetattr(slave, TCSANOW, &t) == 0);
    (void) fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK);
    snprintf(ini, sizeof(ini),
	     "[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	     "execOnStartup = term\r\n"
	     "[screen 0]\r\ndriver = hostvid\r\n"
	     "device = Host Display: 640x480\r\n"
	     "[input]\r\nkeyboardOnly = false\r\n"
	     "[uiFeatures]\r\nexpressOptions = 4041\r\n"
	     "docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	     "launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	     "helpOptions = 0\r\n"
	     "[motif options]\r\nclickSounds = false\r\n"
	     /* COM1 the pseudo terminal; GeoComm's modem on it */
	     "[serial]\r\ndevice1 = %s\r\n"
	     "[modem]\r\nmodems = Test Modem\r\n"
	     "[Test Modem]\r\nport = COM1\r\nbaudRate = 9600\r\n"
	     "[geoComm]\r\nterminal = 2\r\n"
	     /* the sockets: PPP the link of tcpip */
	     "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 120\r\n"
	     "[tcpip]\r\ndriver = tcpip.geo\r\ndriverType = 0\r\n"
	     "link = ppp.geo\r\n"
	     "[ppp]\r\ncompess = true\r\npredictor = 1\r\n"
	     /* GeoComm, token TERM (and manufacturer 0), is the login
	      * application "Manual" */
	     "[login applications]\r\nManual = 5445524d0000\r\n"
	     /* (never the host's printers) */
	     "[spool]\r\nhostPrinters = false\r\n", name);

    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "TLTOP");
    } else
	strcpy(top, "TLTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/serial.geo", serial_geode, serial_geode_size);
    Put("SYSTEM/modem.geo", modem_geode, modem_geode_size);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/tcpip.geo", tcpip_geode, tcpip_geode_size);
    Put("SYSTEM/SOCKET/ppp.geo", ppp_geode, ppp_geode_size);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/config.geo", config_geode, config_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/TERMCAP", NULL, 0);
    Put("USERDATA/TERMCAP/vt100.tc", vt100_tc, vt100_tc_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define TL_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TL_EMBEDDED(TL_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("term    "));
    CHECK(Find("term    ") != 0);
    if (!Find("term    "))
	return 1;
    drv = GeodeLoad("termtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->TMTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 300 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->TMTS_vals[i])

    /* up: GeoComm, with its own port open and no login */
    POLL(9, V(1));
    printf("up: login close %u, hang up %u\n", V(0), V(1));
    CHECK(!V(0) && V(1));

    /* an access point that wants the login application, and the user
     * and the secret the peer wants */
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    ap = GeodeUseLibrary("accpnt.geo", 0, 0, &e);
    CHECK(ap != 0);
    if (ap) {
	void *create = ProcGetLibraryEntry(ap, 0);
	void *setstr = ProcGetLibraryEntry(ap, 3);
	void *setint = ProcGetLibraryEntry(ap, 4);
	void *commit = ProcGetLibraryEntry(ap, 10);

	accpnt = ((CreateAp *) create)(0, 1);
	CHECK(accpnt != 0);
	((SetStr *) setstr)(accpnt, (const char *) 0, "ppp login");
	((SetStr *) setstr)(accpnt, (const char *) 4, "alice");
	((SetStr *) setstr)(accpnt, (const char *) 6, "wonderland");
	((SetInt *) setint)(accpnt, "useLoginApp", 1);
	((SetStr *) setstr)(accpnt, "loginApp", "Manual");
	((CommitFn *) commit)();
    }
    lib = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("socket.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    CHECK(fn[E_REGISTER] && fn[E_CREATE] && fn[E_RECV] && fn[E_OPENMEDIUM]);
    FileSetStandardPath(SP_TOP);
    memset(&P, 0, sizeof(P));
    peerIp = Mirror;
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, PeerThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    memset(&mau, 0, sizeof(mau));
    mau.MU_medium.MET_manuf = MANUFACTURER_ID_GEOWORKS;
    mau.MU_medium.MET_id = GMID_SERIAL_CABLE;
    mau.MU_unitType = MUT_INT;
    mau.MU_unit = 0;				/* COM1 */

    /* ---- 1. the login, then PPP ---- */
    printf("== login\n");
    lLen = 0;
    lbuf[0] = 0;
    peerLogin = 1;
    StartOpen();
    /* GeoComm is the login terminal: its Close in the place of Hang Up */
    POLL(9, V(0) && !V(1));
    printf("login UI: close %u, hang up %u\n", V(0), V(1));
    CHECK(V(0) && !V(1));
    TimerSleep(60);
    Say("login: ");
    POLL(9, !strcmp(st->TMTS_line, "login:"));
    printf("login prompt on GeoComm's screen: \"%s\"\n", st->TMTS_line);
    CHECK(!strcmp(st->TMTS_line, "login:"));
    strcpy(st->TMTS_keys, "bob\r");
    step(8);
    for (i = 0; i < 600 && !op.done; i++)
	TimerSleep(3);
    printf("open: %d, lcp up %d, auth done %d, ipcp %d/%d\n", op.result,
	   P.lcpUp, P.authDone, P.ipcpAcked, P.ipcpOursAcked);
    CHECK(op.done && op.result == SE_NORMAL);
    CHECK(P.lcpUp && P.authDone && P.ipcpAcked && P.ipcpOursAcked);
    /* the login over: GeoComm's UI back, the greeting on its screen */
    POLL(9, !V(0) && V(1));
    printf("login done: close %u, hang up %u\n", V(0), V(1));
    CHECK(!V(0) && V(1));
    mirrored = mirrorBytes = 0;
    if (op.result == SE_NORMAL) {
	int e2;

	Udp();
	e2 = F(CloseMediumFn, E_CLOSEMEDIUM)("tcpip", &mau, 1);
	printf("close medium: %d, terminate requests %d\n", e2, P.termReq);
	CHECK(e2 == 0);
	for (i = 0; i < 100 && !P.termReq; i++)
	    TimerSleep(3);
	CHECK(P.termReq >= 1);
    }
    peerPpp = 0;

    /* ---- 2. the client ends the open while the user logs in ---- */
    printf("== login interrupted\n");
    memset(&P, 0, sizeof(P));
    lLen = 0;
    lbuf[0] = 0;
    peerLogin = 1;
    StartOpen();
    POLL(9, V(0) && !V(1));
    CHECK(V(0) && !V(1));
    TimerSleep(60);
    Say("login: ");
    TimerSleep(60);
    ForceDisconnect();
    for (i = 0; i < 300 && !op.done; i++)
	TimerSleep(3);
    printf("interrupted open: done %d, result %d\n", op.done, op.result);
    CHECK(op.done && op.result != SE_NORMAL);
    POLL(9, !V(0) && V(1));
    printf("after: close %u, hang up %u\n", V(0), V(1));
    CHECK(!V(0) && V(1));
    peerLogin = 0;

    printf("geode checks: %u, failed %u (first at termtest.goc line %u)\n",
	   st->TMTS_checks, st->TMTS_fails, st->TMTS_failLine);
    CHECK(!st->TMTS_fails);

    /* quit: GeoComm gone */
    step(4);
    WAIT_FOR(!Find("term    "));
    CHECK(!Find("term    "));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("termtest"));
    CHECK(!Find("termtest"));
    /* (the UI stays: the access point library and the sockets use it) */
    peerStop = 1;
    TimerSleep(5);
    close(slave);
    close(master);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
