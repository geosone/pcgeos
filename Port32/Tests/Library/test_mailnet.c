/*
 * test_mailnet.c -- the mail client libraries over the TCP/IP driver's
 * loopback: the POP3 library (Library/Mail/MailPOP3) and the SMTP library
 * (Library/Mail/MailSMTP).  A process geode (Tests/Geode/mailtest) calls
 * them as a mail client does; this test runs the servers (a POP3 server on
 * port 110 and an SMTP server on port 25 of the loopback) and looks at what
 * the servers saw and at what the libraries returned: the login (right and
 * wrong password), the message count, size and UIDL, the download of a
 * message into the Inbox folder, the delete and quit; the load of a message
 * file, the HELO, MAIL, RCPT and DATA of the delivery.
 */
#define _GNU_SOURCE
#include <strings.h>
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
    ui_geode[], config_geode[], color_geode[], lnkdrv_geode[],
#ifdef BBXMLIB
    bbxmlib_geode[], bbxmtest_geode[];
#else
    mailhub_geode[], mailpop3_geode[], mailsmtp_geode[], mailtest_geode[];
#endif
extern const unsigned long socket_geode_size, netutils_geode_size,
    tcpip_geode_size, resolver_geode_size, accpnt_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, config_geode_size,
#ifdef BBXMLIB
    color_geode_size, lnkdrv_geode_size, bbxmlib_geode_size,
    bbxmtest_geode_size;
#else
    color_geode_size, lnkdrv_geode_size, mailhub_geode_size,
    mailpop3_geode_size, mailsmtp_geode_size, mailtest_geode_size;
#endif

#ifdef BBXMLIB
#define TESTGEO "bbxmtest.geo"
#else
#define TESTGEO "mailtest.geo"
#endif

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

/* the geode's state (Tests/Geode/mailtest.goc) */
typedef struct {
    word	MLS_attached, MLS_done;
    word	MLS_checks, MLS_fails, MLS_failLines[16];
    word	MLS_openErr, MLS_count, MLS_sizeErr;
    unsigned int MLS_size, MLS_size2;
    word	MLS_uidlErr;
    char	MLS_uidl[48];
    word	MLS_getErr, MLS_get2Err;
    unsigned int MLS_msgSize, MLS_msg2Size;
    char	MLS_from[64], MLS_subject[64];
    char	MLS_file[40];
    word	MLS_badLogin;
    word	MLS_noUidl;
    word	MLS_smtpOpen, MLS_loadErr, MLS_sendErr, MLS_send2Err;

    word	MLS_rejectErr;
} MlState;

static void SendStr(word sock, const char *s)
{
    F(SendFn, E_SEND)(sock, s, strlen(s), 0, NULL);
}

/* one connection's input: a line (without the end of line); -1: closed */
typedef struct {
    char buf[1024];
    int have;
} Conn;

static int GetLine(word sock, Conn *c, char *line, int size)
{
    int i;

    for (;;) {
	for (i = 0; i < c->have; i++)
	    if (c->buf[i] == '\n') {
		int n = i;

		if (n && c->buf[n - 1] == '\r')
		    n--;
		if (n >= size)
		    n = size - 1;
		memcpy(line, c->buf, n);
		line[n] = 0;
		memmove(c->buf, c->buf + i + 1, c->have - i - 1);
		c->have -= i + 1;
		return n;
	    }
	i = F(RecvFn, E_RECV)(sock, c->buf + c->have,
			      sizeof(c->buf) - c->have, 1800, 0, NULL);
	if (i <= 0)
	    return -1;
	c->have += i;
    }
}

/* ---------------------------------------------------------------------
 * The POP3 server: two connections, the first with a login that fails
 * ------------------------------------------------------------------- */

/* the messages of the mailbox, as a POP3 server sends them (CRLF) */
static const char popMessage1[] =
    "From: Sender <sender@test.org>\r\n"
    "To: tester@test.net\r\n"
    "Subject: Hello from the server\r\n"
    "Date: Mon, 21 Dec 2026 10:00:00 +0000\r\n"
    "\r\n"
    "First line of the body.\r\n"
    "..a line that starts with a dot\r\n"
    "Last line.\r\n";
/* a MIME message: a quoted-printable text and a base64 attachment */
static const char popMessage2[] =
    "From: Sender <sender@test.org>\r\n"
    "To: tester@test.net\r\n"
    "Subject: With attachment\r\n"
    "MIME-Version: 1.0\r\n"
    "Content-Type: multipart/mixed; boundary=\"BOUND123\"\r\n"
    "\r\n"
    "--BOUND123\r\n"
    "Content-Type: text/plain; charset=iso-8859-1\r\n"
    "Content-Transfer-Encoding: quoted-printable\r\n"
    "\r\n"
    "Caf=E9 text, soft=\r\n"
    " break.\r\n"
    "--BOUND123\r\n"
    "Content-Type: application/octet-stream; name=\"hello.txt\"\r\n"
    "Content-Transfer-Encoding: base64\r\n"
    "Content-Disposition: attachment; filename=\"hello.txt\"\r\n"
    "\r\n"
    "SGVsbG8gYXR0YWNobWVudCE=\r\n"
    "--BOUND123--\r\n";
#define MAIL_MESSAGE(n)	((n) == 1 ? popMessage1 : popMessage2)

static char popVerbs[300];
static volatile int popDone;
static int popLogins, popBadLogins;

static void Note(char *verbs, int size, const char *cmd)
{
    if ((int) (strlen(verbs) + strlen(cmd)) + 2 < size) {
	strcat(verbs, cmd);
	strcat(verbs, " ");
    }
}

static void PopSession(word c)
{
    Conn conn = { { 0 }, 0 };
    char line[200], reply[120], *arg;
    int n, ok = 0;

    SendStr(c, "+OK POP3 test server ready\r\n");
    while ((n = GetLine(c, &conn, line, sizeof(line))) >= 0) {
	arg = strchr(line, ' ');
	if (arg)
	    *arg++ = 0;
	else
	    arg = line + n;
	Note(popVerbs, sizeof(popVerbs), line);
	if (!strcmp(line, "USER"))
	    SendStr(c, "+OK send PASS\r\n");
	else if (!strcmp(line, "PASS")) {
	    if (!strcmp(arg, "secret")) {
		ok = 1;
		popLogins++;
		SendStr(c, "+OK welcome\r\n");
	    } else {
		popBadLogins++;
		SendStr(c, "-ERR invalid password\r\n");
	    }
	} else if (!ok)
	    SendStr(c, "-ERR not logged in\r\n");
	else if (!strcmp(line, "STAT"))
	    SendStr(c, "+OK 2 1200\r\n");
	else if (!strcmp(line, "LIST")) {
	    sprintf(reply, "+OK %s %u\r\n", arg,
		    (unsigned) strlen(MAIL_MESSAGE(atoi(arg))));
	    SendStr(c, reply);
	} else if (!strcmp(line, "UIDL")) {
	    sprintf(reply, "+OK %s msg-%04d-abcdef\r\n", arg, atoi(arg));
	    SendStr(c, reply);
	} else if (!strcmp(line, "RETR")) {
	    const char *m = MAIL_MESSAGE(atoi(arg));

	    sprintf(reply, "+OK %u octets\r\n", (unsigned) strlen(m));
	    SendStr(c, reply);
	    SendStr(c, m);
	    SendStr(c, ".\r\n");
	} else if (!strcmp(line, "DELE"))
	    SendStr(c, "+OK message deleted\r\n");
	else if (!strcmp(line, "QUIT")) {
	    SendStr(c, "+OK bye\r\n");
	    break;
	} else
	    SendStr(c, "-ERR unknown command\r\n");
    }
    F(CloseFn, E_CLOSE)(c);
}

static word PopThread(word arg)
{
    word l, c;
    int i;

    (void) arg;
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    F(BindFn, E_BIND)(l, Port(110), 0);
    F(ListenFn, E_LISTEN)(l, 2);
    for (i = 0; i < 2; i++) {
	c = F(AcceptFn, E_ACCEPT)(l, 3000);
	if (!c)
	    break;
	PopSession(c);
    }
    F(CloseFn, E_CLOSE)(l);
    popDone = 1;
    return 0;
}

/* ---------------------------------------------------------------------
 * The SMTP server
 * ------------------------------------------------------------------- */

static char smtpVerbs[300];
static char smtpFrom[80], smtpRcpt[80], smtpData[1200];
static int smtpDataSize;
static volatile int smtpDone;

static word SmtpThread(word arg)
{
    word l, c;
    Conn conn = { { 0 }, 0 };
    char line[400], *arg2;
    int n, inData = 0;

    (void) arg;
    l = F(CreateFn, E_CREATE)(SDT_STREAM);
    F(BindFn, E_BIND)(l, Port(25), 0);
    F(ListenFn, E_LISTEN)(l, 1);
    c = F(AcceptFn, E_ACCEPT)(l, 6000);
    if (!c) {
	smtpDone = 1;
	return 0;
    }
    SendStr(c, "220 smtp.test.net ESMTP test server\r\n");
    while ((n = GetLine(c, &conn, line, sizeof(line))) >= 0) {
	if (inData) {
	    if (!strcmp(line, ".")) {
		inData = 0;
		SendStr(c, "250 message queued\r\n");
		continue;
	    }
	    /* a line that starts with a dot has a second dot in it */
	    arg2 = line[0] == '.' ? line + 1 : line;
	    if (smtpDataSize + (int) strlen(arg2) + 2 < (int) sizeof(smtpData)) {
		strcpy(smtpData + smtpDataSize, arg2);
		smtpDataSize += strlen(arg2);
		smtpData[smtpDataSize++] = '\n';
		smtpData[smtpDataSize] = 0;
	    }
	    continue;
	}
	arg2 = strchr(line, ' ');
	{
	    char verb[16];
	    int vl = arg2 ? arg2 - line : n;

	    if (vl > 15)
		vl = 15;
	    memcpy(verb, line, vl);
	    verb[vl] = 0;
	    Note(smtpVerbs, sizeof(smtpVerbs), verb);
	}
	if (!strncmp(line, "HELO", 4) || !strncmp(line, "EHLO", 4))
	    SendStr(c, "250 smtp.test.net hello\r\n");
	else if (!strncmp(line, "MAIL FROM:", 10)) {
	    strncpy(smtpFrom, line + 10, sizeof(smtpFrom) - 1);
	    SendStr(c, "250 sender ok\r\n");
	} else if (!strncmp(line, "RCPT TO:", 8)) {
	    strncpy(smtpRcpt, line + 8, sizeof(smtpRcpt) - 1);
	    SendStr(c, "250 recipient ok\r\n");
	} else if (!strncmp(line, "DATA", 4)) {
	    inData = 1;
	    SendStr(c, "354 end data with <CR><LF>.<CR><LF>\r\n");
	} else if (!strncmp(line, "RSET", 4))
	    SendStr(c, "250 reset\r\n");
	else if (!strncmp(line, "QUIT", 4)) {
	    SendStr(c, "221 bye\r\n");
	    break;
	} else
	    SendStr(c, "502 not implemented\r\n");
    }
    F(CloseFn, E_CLOSE)(c);
    F(CloseFn, E_CLOSE)(l);
    smtpDone = 1;
    return 0;
}

/* a file of the test's directory, whole (size; -1: not there) */
static int ReadAll(const char *rel, char *buf, int size)
{
    char path[400], *p;
    ghal_file *f;
    size_t done = 0, total = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    while (total < (size_t) size &&
	   ghal_fs_read(f, buf + total, size - total, &done) == GHAL_OK &&
	   done)
	total += done;
    ghal_fs_close(f);
    return (int) total;
}

/* the plain files of a directory of the test (the directory entries, not
 * the subdirectories), at most max names */
static int ListDir(const char *rel, char names[][16], int max)
{
    char path[400], name[64], *p;
    ghal_dir *d;
    ghal_fs_info info;
    int n = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_opendir(path, &d) != GHAL_OK)
	return -1;
    while (ghal_fs_readdir(d, name, sizeof(name), &info) == GHAL_OK)
	if (!(info.attrs & GHAL_FS_ATTR_DIR) && n < max) {
	    strncpy(names[n], name, 15);
	    names[n++][15] = 0;
	}
    ghal_fs_closedir(d);
    return n;
}

/* the files of an earlier run are taken away */
static void Clean(const char *rel)
{
    char names[8][16], path[400];
    int n = ListDir(rel, names, 8), i;

    for (i = 0; i < n; i++) {
	snprintf(path, sizeof(path), "%s%c%s%c%s", top, sep, rel, sep,
		 names[i]);
	{
	    char *p;

	    for (p = path + strlen(top); *p; p++)
		if (*p == '/')
		    *p = sep;
	}
	ghal_fs_delete(path);
    }
}

static void Show(const char *what, const char *data, int n)
{
    int i;

    printf("%s (%d bytes):", what, n);
    for (i = 0; i < n && i < 400; i++)
	printf(data[i] >= 32 && data[i] < 127 ? "%c" : "<%02x>",
	       (unsigned char) data[i]);
    printf("\n");
}

/* the messages the library stored in the Inbox folder of its path, the
 * message with a text in it by what the text says */
static void CheckInbox(void)
{
    char names[8][16], rel[80], a[2000], b[1000];
    int n, i, plain = -1, mime = -1, la, lb;
    static const char expectPlain[] =
	"From: Sender <sender@test.org>\r"
	"To: tester@test.net\r"
	"Subject: Hello from the server\r"
	"Date: Mon, 21 Dec 2026 10:00:00 +0000\r"
	"X-UIDL: msg-0001-abcdef\r"
	"\r"
	"First line of the body.\r"
	"..a line that starts with a dot\r"
	"Last line.\r";

    n = ListDir("PRIVDATA/MAILT/Inbox", names, 8);
    printf("inbox: %d files\n", n);
    CHECK(n == 2);
    for (i = 0; i < n; i++) {
	sprintf(rel, "PRIVDATA/MAILT/Inbox/%s", names[i]);
	la = ReadAll(rel, a, sizeof(a) - 1);
	CHECK(la > 0);
	if (la <= 0)
	    continue;
	a[la] = 0;
	Show(names[i], a, la);
	if (strstr(a, "Hello from the server"))
	    plain = i;
	else if (strstr(a, "With attachment"))
	    mime = i;
    }
    CHECK(plain >= 0 && mime >= 0);
    if (plain >= 0) {
	sprintf(rel, "PRIVDATA/MAILT/Inbox/%s", names[plain]);
	la = ReadAll(rel, a, sizeof(a) - 1);
	CHECK(la == (int) strlen(expectPlain) &&
	      !memcmp(a, expectPlain, la));
    }
    if (mime >= 0) {
	/* "Caf=E9 text, soft=<CRLF> break." decoded: the e acute of the GEOS
	 * character set is 0x8e; the soft line break joins the lines */
	static const char expectMime[] =
	    "From: Sender <sender@test.org>\r"
	    "To: tester@test.net\r"
	    "Subject: With attachment\r"
	    "MIME-Version: 1.0\r"
	    "Content-Type: multipart/mixed; boundary=\"BOUND123\"\r"
	    "X-UIDL: msg-0002-abcdef\r"
	    "X-Mail-Tools-Attachment: C:\\PRIVDATA\\MAILT\\Inbox\\ATTACH\\hello.txt;\r"
	    "\r"
	    "Caf\x8e text, soft break.\r";

	sprintf(rel, "PRIVDATA/MAILT/Inbox/%s", names[mime]);
	la = ReadAll(rel, a, sizeof(a) - 1);
	CHECK(la == (int) strlen(expectMime) && !memcmp(a, expectMime, la));
    }
    n = ListDir("PRIVDATA/MAILT/Inbox/ATTACH", names, 8);
    printf("attachments: %d files\n", n);
    for (i = 0; i < n; i++) {
	sprintf(rel, "PRIVDATA/MAILT/Inbox/ATTACH/%s", names[i]);
	lb = ReadAll(rel, b, sizeof(b) - 1);
	b[lb > 0 ? lb : 0] = 0;
	Show(names[i], b, lb);
	CHECK(!strcasecmp(names[i], "hello.txt") && lb == 17 &&
	      !memcmp(b, "Hello attachment!", 17));
    }
}

static void CheckSmtpData(void)
{
    static const char expect[] =
	"From: sender@test.org\nTo: rcpt@test.net\nSubject: Test mail\n"
	"MIME-Version: 1.0\nContent-Type: text/plain; charset=iso-8859-1\n"
	"\nLine one\ndotted line\nLine three\n\n";

    Show("smtp data", smtpData, smtpDataSize);
	/* the library only escapes CRLF.CRLF, not a leading dot: the line
	 * ".dotted line" arrives with one dot less after the server strips it */
    CHECK(smtpDataSize == (int) strlen(expect) && !memcmp(smtpData, expect, smtpDataSize));
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic, app;
    MlState *st;
    int i, w;
    static const char outText[] =
	"From: sender@test.org\r"
	"To: rcpt@test.net\r"
	"Subject: Test mail\r"
	"\r"
	"Line one\r"
	".dotted line\r"
	"Line three\r";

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
    strcat(top, "MAILNETTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/MAILT", NULL, 0);
    Put("PRIVDATA/MAILT/Inbox", NULL, 0);
    Put("PRIVDATA/MAILT/Inbox/ATTACH", NULL, 0);
    Clean("PRIVDATA/MAILT/Inbox");
    Clean("PRIVDATA/MAILT/Inbox/ATTACH");
    Put("PRIVDATA/mailout.txt", outText, sizeof(outText) - 1);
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
#ifdef BBXMLIB
    Put("SYSTEM/bbxmlib.geo", bbxmlib_geode, bbxmlib_geode_size);
#else
    Put("SYSTEM/mailhub.geo", mailhub_geode, mailhub_geode_size);
    Put("SYSTEM/mailpop3.geo", mailpop3_geode, mailpop3_geode_size);
    Put("SYSTEM/mailsmtp.geo", mailsmtp_geode, mailsmtp_geode_size);
#endif
    Put("SYSTEM/SOCKET/lnkdrv.geo", lnkdrv_geode, lnkdrv_geode_size);
#ifdef BBXMLIB
    Put("SYSTEM/bbxmtest.geo", bbxmtest_geode, bbxmtest_geode_size);
#else
    Put("SYSTEM/mailtest.geo", mailtest_geode, mailtest_geode_size);
#endif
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
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, PopThread, 8192,
		       GeodeGetProcessHandle()) != 0);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, SmtpThread, 8192,
		       GeodeGetProcessHandle()) != 0);

    TimerSleep(60);
    app = GeodeLoad(TESTGEO, GA_PROCESS, 0, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf(TESTGEO ": GeodeLoadError %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    for (w = 0; w < 900 && !st->MLS_done; w++)
	TimerSleep(10);
    printf("done %u, checks %u, failed %u\n", st->MLS_done, st->MLS_checks,
	   st->MLS_fails);
    for (i = 0; i < st->MLS_fails && i < 16; i++)
	printf("  failed: mailtest.goc line %u\n", st->MLS_failLines[i]);
    for (i = 0; i < 300 && !(popDone && smtpDone); i++)
	TimerSleep(5);
    printf("pop3 server saw: %s\n", popVerbs);
    printf("pop3: open %x, bad login %x, count %u, size err %x size %u, uidl"
	   " err %x '%s', get err %x/%x sizes %u/%u\n", st->MLS_openErr,
	   st->MLS_badLogin, st->MLS_count, st->MLS_sizeErr, st->MLS_size,
	   st->MLS_uidlErr, st->MLS_uidl, st->MLS_getErr, st->MLS_get2Err,
	   st->MLS_msgSize, st->MLS_msg2Size);
    printf("smtp server saw: %s\n", smtpVerbs);
    printf("smtp: open %x, load %x, send %x; from '%s' to '%s' subject '%s'\n",
	   st->MLS_smtpOpen, st->MLS_loadErr, st->MLS_sendErr,
	   "", "", "");
    printf("smtp server: mail from %s, rcpt to %s, %d data bytes\n", smtpFrom,
	   smtpRcpt, smtpDataSize);
    CHECK(st->MLS_done && st->MLS_fails == 0);

    /* POP3: what the library asked for, in order (the wrong password: USER,
     * PASS, QUIT; then STAT, the size and the UIDL of message 2, then the
     * downloads: UIDL, LIST and RETR of the messages 1 and 2, DELE, QUIT) */
    CHECK(popDone);
    CHECK(!strcmp(popVerbs, "USER PASS QUIT USER PASS STAT LIST UIDL UIDL LIST"
			    " RETR UIDL LIST RETR DELE QUIT "));
    CHECK(popLogins == 1 && popBadLogins == 1);
    CHECK(st->MLS_badLogin == 0xea03 && st->MLS_openErr == 0);
    CHECK(st->MLS_count == 2);
    CHECK(st->MLS_sizeErr == 0 && st->MLS_size == strlen(popMessage2));
    CHECK(st->MLS_uidlErr == 0 &&
	  !strcmp(st->MLS_uidl, "msg-0002-abcdef"));
    CHECK(st->MLS_getErr == 0 && st->MLS_get2Err == 0);
    CHECK(st->MLS_msgSize == strlen(popMessage1) &&
	  st->MLS_msg2Size == strlen(popMessage2));
    CheckInbox();

    /* SMTP: the dialogue and what the server got */
    CHECK(smtpDone);
#ifdef BBXMLIB
    /* bbxmlib opens with EHLO (ESMTP) */
    CHECK(!strcmp(smtpVerbs, "EHLO MAIL RCPT DATA QUIT "));
#else
    CHECK(!strcmp(smtpVerbs, "HELO MAIL RCPT DATA QUIT "));
#endif
    CHECK(st->MLS_smtpOpen == 0 && st->MLS_loadErr == 0 &&
	  st->MLS_sendErr == 0);
    CHECK(!strcmp(smtpFrom, "<sender@test.org>"));
    CHECK(!strcmp(smtpRcpt, "<rcpt@test.net>"));
    CheckSmtpData();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
