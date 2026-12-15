/*
 * test_resolver.c -- the resolver library (Library/Resolver, resolver.geo),
 * called through its entries (the order of resolver32.gp, that of
 * resolver.gp): ResolverResolveAddress, ResolverDeleteCache, the DHCP name
 * servers.
 *
 * The domain "tcpip" is a socket data driver for the test (dnsdrv in
 * Tests/Geode: the loopback driver's datagrams and a medium that opens), a
 * thread of the test is the name server on port 53 of that domain and the
 * DHCP name server list holds an address for it:
 *   - an address is resolved, the question the name server sees is
 *     the one of the request (name, type, class, recursion desired);
 *   - the answer is cached: a second request does not ask again;
 *   - a CNAME with its address, in one answer or in the next;
 *   - a name that does not exist (RE_HOST_NOT_AVAILABLE), a server that
 *     does not answer (RE_TEMPORARY after the client timeout);
 *   - the cache is deleted, the library ends and writes its file
 *     (PRIVDATA/rescache), a new start reads it and answers from it.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <timer.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char resolver_geode[], accpnt_geode[], socket_geode[],
    netutils_geode[], dnsdrv_geode[], ansic_geode[], math_geode[],
    ui_geode[], config_geode[], color_geode[];
extern const unsigned long resolver_geode_size, accpnt_geode_size,
    socket_geode_size, netutils_geode_size, dnsdrv_geode_size,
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
typedef struct {
    SAddr	sa;
    unsigned char addr[16];
    char	dom[16];
} FullAddr;

typedef struct { word port, manuf; } SPort;
typedef unsigned short CreateFn(int);
typedef int BindFn(word, SPort, word);
typedef int SendFn(word, const void *, int, word, SAddr *);
typedef int RecvFn(word, void *, int, int, word, SAddr *);
typedef int CloseFn(word);
typedef word ResolveFn(const char *, word, word, dword *);
typedef void VoidFn(void);
typedef void DhcpFn(const unsigned char *, word);

#define SE_TIMED_OUT	13
#define SSF_ADDRESS	0x8000
#define SRF_ADDRESS	0x8000
enum { E_CREATE = 1, E_BIND = 2, E_SEND = 12, E_RECV = 13, E_CLOSE = 15 };
enum { R_RESOLVE = 0, R_DELETE = 3, R_ADD = 8, R_REMOVE = 9 };
enum { RE_NO_ERROR = 0, RE_TEMPORARY = 3, RE_HOST_NOT_AVAILABLE = 5 };

static void *sfn[16], *rfn[16];

/* ----- the name server ----- */

static volatile int stopServer, queries, wwwQueries, aliasQueries;
static unsigned char lastQuestion[300];
static int lastQuestionLen, lastFlags;

/* name as the labels' form to "a.b.c"; returns the length used */
static int NameToText(const unsigned char *p, char *out)
{
    int o = 0, w = 0;

    while (p[o]) {
	int l = p[o];

	if (w)
	    out[w++] = '.';
	memcpy(out + w, p + o + 1, l);
	w += l;
	o += l + 1;
    }
    out[w] = 0;
    return o + 1;
}

static int PutName(unsigned char *o, const char *s)
{
    int w = 0;

    while (*s) {
	const char *dot = strchr(s, '.');
	int l = dot ? (int) (dot - s) : (int) strlen(s);

	o[w++] = l;
	memcpy(o + w, s, l);
	w += l;
	s += l + (dot ? 1 : 0);
    }
    o[w++] = 0;
    return w;
}

static int PutRR(unsigned char *o, const unsigned char *owner, int ownerLen,
		 int type, const unsigned char *data, int dlen)
{
    int w = 0;

    memcpy(o, owner, ownerLen);
    w += ownerLen;
    o[w++] = type >> 8; o[w++] = type;
    o[w++] = 0; o[w++] = 1;			/* IN */
    o[w++] = 0; o[w++] = 0; o[w++] = 0x0e; o[w++] = 0x10;	/* ttl 3600 */
    o[w++] = dlen >> 8; o[w++] = dlen;
    memcpy(o + w, data, dlen);
    return w + dlen;
}

static word ServerThread(word arg)
{
    word s = ((CreateFn *) sfn[E_CREATE])(0);
    SPort p = { 53, 12 };

    (void) arg;
    CHECK(s != 0);
    CHECK(((BindFn *) sfn[E_BIND])(s, p, 0) == 0);
    while (!stopServer) {
	unsigned char in[600], out[600];
	FullAddr from, to;
	int n, qlen, w, an = 0, rcode = 0;
	char name[260];
	unsigned type;

	memset(&from, 0, sizeof(from));
	from.sa.domain = from.dom;
	from.sa.domainSize = sizeof(from.dom);
	from.sa.addressSize = sizeof(from.addr);
	n = ((RecvFn *) sfn[E_RECV])(s, in, sizeof(in), 20, SRF_ADDRESS,
				     &from.sa);
	if (n < 12)
	    continue;
	qlen = NameToText(in + 12, name);
	type = (in[12 + qlen] << 8) | in[13 + qlen];
	queries++;
	lastQuestionLen = qlen + 4;
	memcpy(lastQuestion, in + 12, lastQuestionLen);
	lastFlags = in[2] | (in[3] << 8);
	memcpy(out, in, 2);			/* the id */
	out[2] = 0x81;				/* QR, RD */
	memset(out + 4, 0, 8);
	out[5] = 1;
	memcpy(out + 12, in + 12, qlen + 4);
	w = 12 + qlen + 4;
	if (type == 1 && !strcmp(name, "www.example.com")) {
	    static const unsigned char ip[4] = { 10, 1, 2, 3 };

	    wwwQueries++;
	    out[3] = 0x80;
	    w += PutRR(out + w, (const unsigned char[]) { 0xc0, 12 }, 2, 1,
		       ip, 4);
	    an = 1;
	} else if (type == 1 && !strcmp(name, "alias.example.com")) {
	    static const unsigned char ip[4] = { 10, 1, 2, 3 };
	    unsigned char cn[40], www[40];
	    int cl = PutName(cn, "www.example.com"), wl;

	    aliasQueries++;
	    out[3] = 0x80;
	    w += PutRR(out + w, (const unsigned char[]) { 0xc0, 12 }, 2, 5,
		       cn, cl);
	    wl = PutName(www, "www.example.com");
	    w += PutRR(out + w, www, wl, 1, ip, 4);
	    an = 2;
	} else if (!strcmp(name, "nx.example.com")) {
	    out[3] = 0x83;			/* RA, name error */
	    rcode = 3;
	} else if (!strcmp(name, "slow.example.com"))
	    continue;				/* no answer */
	else
	    out[3] = 0x80;
	(void) rcode;
	out[7] = an;
	memset(&to, 0, sizeof(to));
	to.sa.port = from.sa.port;
	to.sa.manuf = 12;
	to.sa.domain = to.dom;
	strcpy(to.dom, "tcpip");
	to.sa.domainSize = 6;
	to.sa.addressSize = 9;
	to.addr[0] = 3;
	to.addr[2] = 1;
	((SendFn *) sfn[E_SEND])(s, out, w, SSF_ADDRESS, &to.sa);
    }
    ((CloseFn *) sfn[E_CLOSE])(s);
    return 0;
}

static word Resolve(const char *name, unsigned char *ip)
{
    dword v = 0;
    word e = ((ResolveFn *) rfn[R_RESOLVE])(name, (word) strlen(name), 0, &v);

    ip[0] = v; ip[1] = v >> 8; ip[2] = v >> 16; ip[3] = v >> 24;
    return e;
}


static GeodeHandle StartResolver(void)
{
    GeodeLoadError e;
    GeodeHandle lib;
    int i;

    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("resolver.geo", 0, 0, &e);
    FileSetStandardPath(SP_TOP);

    if (!lib) {
	printf("resolver.geo: GeodeLoadError %d\n", (int) e);
	return 0;
    }
    for (i = 0; i < 10; i++)
	rfn[i] = ProcGetLibraryEntry(lib, i);
    return lib;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, sock, ansic;
    unsigned char ip[4];
    static const unsigned char dns[4] = { 10, 0, 0, 53 };
    int i, q;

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
    strcat(top, "RESTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/resolver.geo", resolver_geode, resolver_geode_size);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/socket.geo", socket_geode, socket_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/SOCKET/dnsdrv.geo", dnsdrv_geode, dnsdrv_geode_size);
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
    {
	char cache[300];

	sprintf(cache, "%s%cPRIVDATA%crescache", top, sep, sep);
	remove(cache);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    InitFileWriteStringSection("socket", "domains", "tcpip");
    InitFileWriteString("tcpip", "driver", "dnsdrv.geo");
    InitFileWriteInteger("tcpip", "driverType", 0);
    InitFileWriteInteger("resolver", "clientTimeout", 240);
    InitFileWriteInteger("resolver", "detachDelay", 2);
    InitFileCommit();
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    CHECK(GeodeUseLibrary("config.geo", 0, 0, &e) != 0);
    sock = GeodeUseLibrary("socket.geo", 0, 0, &e);
    CHECK(sock != 0);
    if (!sock)
	return 1;
    for (i = 0; i < 16; i++)
	sfn[i] = ProcGetLibraryEntry(sock, i);
    FileSetStandardPath(SP_TOP);
    lib = StartResolver();
    if (!lib)
	return 1;
    CHECK(rfn[R_RESOLVE] && rfn[R_DELETE] && rfn[R_ADD] && rfn[R_REMOVE]);

    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, ServerThread, 8192,
		       KernelThisThread()) != 0);
    TimerSleep(30);

    /* no name server: no address */
    CHECK(Resolve("www.example.com", ip) != RE_NO_ERROR);
    q = queries;
    CHECK(q == 0);

    /* the name server (the DHCP list) */
    ((DhcpFn *) rfn[R_ADD])(dns, 4);
    memset(ip, 0, 4);
    CHECK(Resolve("www.example.com", ip) == RE_NO_ERROR);
    CHECK(ip[0] == 10 && ip[1] == 1 && ip[2] == 2 && ip[3] == 3);
    CHECK(queries == 1 && wwwQueries == 1);
    /* the question: the name, A, IN, recursion desired */
    CHECK(lastQuestionLen == 17 + 4 && lastQuestion[0] == 3 &&
	  !memcmp(lastQuestion + 1, "www", 3) &&
	  lastQuestion[lastQuestionLen - 4] == 0 &&
	  lastQuestion[lastQuestionLen - 3] == 1 &&
	  lastQuestion[lastQuestionLen - 2] == 0 &&
	  lastQuestion[lastQuestionLen - 1] == 1);
    CHECK(lastFlags == 0x0001);		/* RD, the first byte */

    /* from the cache */
    memset(ip, 0, 4);
    CHECK(Resolve("WWW.Example.COM", ip) == RE_NO_ERROR);
    CHECK(ip[3] == 3 && queries == 1);

    /* a CNAME and the address in one answer */
    memset(ip, 0, 4);
    CHECK(Resolve("alias.example.com", ip) == RE_NO_ERROR);
    CHECK(ip[0] == 10 && ip[3] == 3 && aliasQueries == 1);

    /* a name that does not exist */
    CHECK(Resolve("nx.example.com", ip) == RE_HOST_NOT_AVAILABLE);

    /* a server that does not answer: the client gives up */
    CHECK(Resolve("slow.example.com", ip) == RE_TEMPORARY);

    /* the cache goes, the name is asked for again */
    ((VoidFn *) rfn[R_DELETE])();
    TimerSleep(30);
    q = wwwQueries;
    CHECK(Resolve("www.example.com", ip) == RE_NO_ERROR && wwwQueries == q + 1);

    /* the threads of the library go after [resolver] detachDelay seconds
     * without a client; the library ends and writes the cache */
    TimerSleep(60 * 5);
    GeodeFreeLibrary(lib);
    TimerSleep(30);

    lib = StartResolver();
    CHECK(lib != 0);
    if (lib) {
	((DhcpFn *) rfn[R_ADD])(dns, 4);
	q = queries;
	memset(ip, 0, 4);
	CHECK(Resolve("www.example.com", ip) == RE_NO_ERROR);
	CHECK(ip[0] == 10 && ip[3] == 3 && queries == q);
    }
    stopServer = 1;
    TimerSleep(60);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
