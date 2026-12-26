/*
 * test_mbtransmit.c -- the transmit thread of the Mailbox library (Library/
 * Mailbox/Outbox/outboxTransmit*.c, Port32/ABI.md 13gj): messages go through
 * the transport driver dmtrans (it logs every call and fails as the mode
 * file says): prepare, connect, transmit, end; what goes wrong (a driver
 * that cannot prepare, connect, transmit, a lost connection, a cancel);
 * the marks of the addresses, the queue of messages, the clean-up.  What
 * goes to the application object is recorded here.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "mailboxInt.h"

extern const unsigned char dmbody_geode[], dmtrans_geode[];
extern const unsigned long dmbody_geode_size, dmtrans_geode_size;

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void Path(char *dst, const char *rel)
{
    sprintf(dst, "%s/%s", top, rel);
}

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    Path(path, rel);
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    ghal_fs_close(f);
}

static int Exists(const char *rel)
{
    char path[300];
    ghal_file *f;

    Path(path, rel);
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return 0;
    ghal_fs_close(f);
    return 1;
}

static void Remove(const char *rel)
{
    char path[300];

    Path(path, rel);
    remove(path);
}

/* what goes to the application object */
static struct { word msg; dword cx, dx, bp; word flags; } appMsgs[256];
static int appCount;

dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    if (appCount < 256) {
	appMsgs[appCount].msg = message;
	appMsgs[appCount].cx = cx;
	appMsgs[appCount].dx = dx;
	appMsgs[appCount].bp = bp;
	appMsgs[appCount].flags = flags;
	appCount++;
    }
    switch (message) {
    case MAM_DISPLAY_OUTBOX_PANEL:
	if (dx)
	    MemFree(dx);
	if (cx == MDPT_BY_TRANSPORT && bp)
	    MemFree(bp);
	break;
    case MAM_OUTBOX_CONFIRMATION:
    case MAM_OUTBOX_SENDABLE_CONFIRMATION:
    case MAM_NOTIFY_UNSENDABLE:
	DBQFree(MailboxGetAdminFile(), (cx << 16) | dx);
	break;
    }
    return 0;
}

static int CountApp(word msg)
{
    int i, n = 0;

    for (i = 0; i < appCount; i++)
	if (appMsgs[i].msg == msg)
	    n++;
    return n;
}

static int FindApp(word msg, int nth)
{
    int i;

    for (i = 0; i < appCount; i++)
	if (appMsgs[i].msg == msg && !nth--)
	    return i;
    return -1;
}

GeodeHandle MainOwner(void)
{
    return GeodeGetProcessHandle();
}

void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
}

void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}

typedef struct {
    int n;
    word state[4], medium[4], next[4], tries[4], list[4], reason[4];
    byte dup[4];
} AddrState;

static Boolean AddrCb(MailboxInternalTransAddr *a, optr arr, optr msg,
		      void *data)
{
    AddrState *s = data;

    (void) arr; (void) msg;
    if (s->n < 4) {
	s->state[s->n] = MTF_STATE(a);
	s->medium[s->n] = a->MITA_medium;
	s->next[s->n] = a->MITA_next;
	s->tries[s->n] = a->MITA_flags & MTF_TRIES_MASK;
	s->list[s->n] = a->MITA_addrList;
	s->reason[s->n] = a->MITA_reason;
	s->dup[s->n] = (a->MITA_flags & MTF_DUP_BIT) != 0;
    }
    s->n++;
    return FALSE;
}

static void State(MailboxMessage m, AddrState *s)
{
    memset(s, 0, sizeof(*s));
    MessageAddrEnum(m, AddrCb, s);
}

static MailboxRegisterMessageArgs Args(const char *summary, FileDateAndTime start)
{
    MailboxRegisterMessageArgs a;

    memset(&a, 0, sizeof(a));
    a.MRA_bodyStorage.MS_id = 1;
    a.MRA_bodyStorage.MS_manuf = 4;
    a.MRA_bodyFormat.MDF_id = 2;
    a.MRA_bodyRef = "out";
    a.MRA_bodyRefLen = 4;
    a.MRA_transport.MT_id = 5;
    a.MRA_transport.MT_manuf = 4;
    a.MRA_summary = summary;
    memcpy(a.MRA_destApp.GT_chars, "TEST", 4);
    a.MRA_startBound = start;
    a.MRA_endBound = MAILBOX_ETERNITY;
    return a;
}

static void Addr(MailboxTransAddr *t, const char *opaque, const char *user)
{
    t->MTA_transAddr = opaque;
    t->MTA_transAddrLen = (word) strlen(opaque);
    t->MTA_userTransAddr = user;
}

extern int OutboxInterimAnswerYes;

/* the log of the driver, as text */
static char logText[512];

static void ReadLog(void)
{
    char path[300];
    ghal_file *f;
    size_t got = 0;

    logText[0] = 0;
    Path(path, "PRIVDATA/dmtrans.log");
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return;
    ghal_fs_read(f, logText, sizeof(logText) - 1, &got);
    logText[got] = 0;
    ghal_fs_close(f);
}

static int LogCount(char kind)
{
    const char *p;
    int n = 0, start = 1;

    ReadLog();
    for (p = logText; *p; p++) {
	if (start && *p == kind)
	    n++;
	start = *p == '\n';
    }
    return n;
}

static void Mode(const char *prepare, const char *connect, const char *transmit)
{
    char buf[128];

    sprintf(buf, "%s\n%s\n%s\n", prepare, connect, transmit);
    Remove("PRIVDATA/dmtrans.log");
    Put("PRIVDATA/dmtrans.mode", buf, strlen(buf));
}

/* the transmit threads are gone */
static void WaitIdle(void)
{
    int i;

    for (i = 0; i < 2000 && MainThreadCheckForThreads(); i++)
	usleep(5000);
    CHECK(!MainThreadCheckForThreads());
}

/* a message of one address to the unit a, sent: the TalID of its mark */
static MailboxMessage Register(const char *summary, const char *addr, word *talID)
{
    MailboxRegisterMessageArgs a;
    MailboxTransAddr t[2];
    MailboxMessage m = 0;
    AddrState s;

    Addr(&t[0], addr, "User");
    a = Args(summary, MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 1;
    CHECK(MailboxRegisterMessage(&a, &m) == ME_SUCCESS && m);
    State(m, &s);
    *talID = s.list[0];
    return m;
}

static const char *Reason(MailboxMessage m)
{
    static char text[80];
    AddrState s;
    char *r;

    State(m, &s);
    r = OutboxGetReason(s.reason[0]);
    strncpy(text, r, sizeof(text) - 1);
    MBFree(r);
    return text;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MailboxMessage m, m2;
    MailboxRegisterMessageArgs a;
    MailboxTransAddr t[4];
    AddrState s;
    MediumType medium;
    word talID, talID2;
    VMBlockHandle q;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBTRANSMITTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/MBDATA/dmbody.geo", dmbody_geode, dmbody_geode_size);
    Put("SYSTEM/MBTRANS/dmtrans.geo", dmtrans_geode, dmtrans_geode_size);
    Put("PRIVDATA", NULL, 0);
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("PRIVDATA/dmbody.deleted");
    Remove("PRIVDATA/dmtrans.deleted");
    Remove("PRIVDATA/dmtrans.log");
    Remove("PRIVDATA/dmtrans.mode");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    MainThreadsInit();
    CHECK(!AdminInit());
    medium.MET_id = 7;
    medium.MET_manuf = 4;
    MediaNotifyMediumAvailable(medium, 'a', MUT_INT);
    (void) m2; (void) talID2; (void) a; (void) t; (void) q;

    /* the marks by number: an address and its duplicate move together */
    Addr(&t[0], "ab", "Alice");
    Addr(&t[1], "ab", "Alice 2");
    a = Args("dups", MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 2;
    CHECK(MailboxRegisterMessage(&a, &m) == ME_SUCCESS);
    State(m, &s);
    CHECK(s.list[0] && s.list[0] == s.list[1] && s.dup[1]);
    appCount = 0;
    OTQChangeAddressMarks(m, TID_ADDR_INDEX | 0, 0, MACT_EXISTS);
    State(m, &s);
    CHECK(!s.list[0] && !s.list[1] && s.state[0] == MAS_EXISTS &&
	  s.state[1] == MAS_EXISTS);
    CHECK(CountApp(MAM_BOX_CHANGED) == 1 &&
	  appMsgs[FindApp(MAM_BOX_CHANGED, 0)].bp ==
	  MABC_MAKE(MACT_EXISTS, TRUE, 0));
    MailboxDeleteMessage(m);
    CHECK(!MessageCheckIfValid(m));

    /* a message goes through the driver: prepare, connect, transmit, end;
     * it is deleted, the driver told it is done */
    Mode("o", "o", "o");
    m = Register("one", "ab", &talID);
    CHECK(talID);
    appCount = 0;
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    ReadLog();
    CHECK(!strcmp(logText, "P0\nC\nT0\nE\nD\n"));
    CHECK(!MessageCheckIfValid(m));
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 0);
    CHECK(CountApp(MAM_BOX_CHANGED) >= 6);
    CHECK(CountApp(MAM_NOTIFY_UNSENDABLE) == 0);

    /* two messages for the same unit: both are sent */
    Mode("o", "o", "o");
    m = Register("two a", "ab", &talID);
    m2 = Register("two b", "ab", &talID2);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    CHECK(OutboxTransmitMessage(m2, talID2) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 2 && LogCount('P') == 2);
    CHECK(LogCount('C') >= 1 && LogCount('C') == LogCount('E'));
    CHECK(!MessageCheckIfValid(m) && !MessageCheckIfValid(m2));

    /* the transmission fails: the address waits again, with the reason and
     * one more try */
    Mode("o", "o", "f");
    m = Register("fail", "ab", &talID);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 1 && LogCount('E') == 1);
    State(m, &s);
    CHECK(MessageCheckIfValid(m) && s.state[0] == MAS_EXISTS && !s.list[0]);
    CHECK(s.tries[0] == 1 && !strcmp(Reason(m), "rejected"));
    MailboxDeleteMessage(m);

    /* no connection: nothing is sent, no end of connection */
    Mode("o", "f", "o");
    m = Register("noconn", "ab", &talID);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('C') == 1 && LogCount('T') == 0 && LogCount('E') == 0);
    State(m, &s);
    CHECK(s.state[0] == MAS_EXISTS && !s.list[0] && s.tries[0] == 1);
    CHECK(!strcmp(Reason(m), "no connection"));
    MailboxDeleteMessage(m);

    /* the message cannot be sent at all: the application object is told */
    Mode("u", "o", "o");
    m = Register("unsendable", "ab", &talID);
    appCount = 0;
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('P') == 1 && LogCount('C') == 0);
    CHECK(CountApp(MAM_NOTIFY_UNSENDABLE) == 1);
    State(m, &s);
    CHECK(s.state[0] == MAS_EXISTS && !s.list[0]);
    MailboxDeleteMessage(m);

    /* the user cancels the preparation */
    Mode("c", "o", "o");
    m = Register("prepcancel", "ab", &talID);
    appCount = 0;
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('C') == 0 && CountApp(MAM_NOTIFY_UNSENDABLE) == 0);
    State(m, &s);
    CHECK(s.state[0] == MAS_EXISTS && !s.list[0]);
    MailboxDeleteMessage(m);

    /* the user cancels while it is sent */
    Mode("o", "o", "x");
    m = Register("cancel", "ab", &talID);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 1 && LogCount('E') == 1);
    State(m, &s);
    CHECK(s.state[0] == MAS_EXISTS && !s.list[0] && s.tries[0] == 1);
    CHECK(!strcmp(Reason(m), "stopped"));
    MailboxDeleteMessage(m);

    /* the connection is lost and the user wants another try: it is sent
     * the second time */
    OutboxInterimAnswerYes = 1;
    Mode("o", "o", "l");
    m = Register("lost", "ab", &talID);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 2 && LogCount('C') == 2);
    CHECK(!MessageCheckIfValid(m));

    /* ... and does not: it waits */
    OutboxInterimAnswerYes = 0;
    Mode("o", "o", "l");
    m = Register("lost2", "ab", &talID);
    CHECK(OutboxTransmitMessage(m, talID) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 1);
    State(m, &s);
    CHECK(MessageCheckIfValid(m) && s.state[0] == MAS_EXISTS && !s.list[0]);
    CHECK(!strcmp(Reason(m), "line dropped"));
    MailboxDeleteMessage(m);
    OutboxInterimAnswerYes = 1;

    /* a queue of messages: the transports sort it out */
    Mode("o", "o", "o");
    m = Register("queue", "ab", &talID);
    q = MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
    DBQAdd(MailboxGetAdminFile(), q, m);
    CHECK(OutboxTransmitMessageQueue(talID, q) == ME_SUCCESS);
    WaitIdle();
    CHECK(LogCount('T') == 1 && !MessageCheckIfValid(m));

    /* a queue that cannot be sent: the addresses are unmarked */
    m = Register("cleanup", "ab", &talID);
    q = MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
    DBQAdd(MailboxGetAdminFile(), q, m);
    OutboxCleanupFailedTransmitQueue(talID, q);
    State(m, &s);
    CHECK(!s.list[0]);
    MailboxDeleteMessage(m);

    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 0);
    AdminExit();
    MainThreadsExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
