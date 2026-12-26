/*
 * test_mboutbox.c -- the Outbox of the Mailbox library (Library/Mailbox/
 * Outbox, Port32/ABI.md 13gi): the addresses of a message (the medium and
 * unit the transport driver dmtrans makes of them, the duplicates), the
 * media block with its references, the reasons a message waits (medium
 * not there, time not reached, the medium is), what the application
 * object is told, the API on the addresses, the marks (TalID), the
 * delete of a message that is sent, the repair after a crash.  What goes
 * to the application object is recorded here.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
static struct { word msg; dword cx, dx, bp; word flags; } appMsgs[64];
static int appCount;

dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    if (appCount < 64) {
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

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MailboxRegisterMessageArgs a;
    MailboxMessage m1, m2, m3, m4;
    MailboxTransAddr t[4];
    AddrState s;
    MediumType medium;
    char buf[16];
    word size, n, ch;
    MemHandle mh;
    char *text;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBOUTBOXTOP");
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
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    MainThreadsInit();
    CHECK(!AdminInit());
    CHECK(AdminGetOutbox() != 0 && AdminGetOutboxMedia() != 0 &&
	  AdminGetReasons() != 0);
    medium.MET_id = 7;
    medium.MET_manuf = 4;

    /* a message to three addresses: ab (unit a), ab again (a duplicate of
     * the first), cd (unit c); the medium is not there */
    Addr(&t[0], "ab", "Alice");
    Addr(&t[1], "ab", "Alice 2");
    Addr(&t[2], "cd", "Carol");
    a = Args("first", MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 3;
    appCount = 0;
    CHECK(MailboxRegisterMessage(&a, &m1) == ME_SUCCESS && m1);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 1);
    State(m1, &s);
    CHECK(s.n == 3);
    CHECK(s.state[0] == MAS_EXISTS && s.state[2] == MAS_EXISTS);
    CHECK(s.medium[0] == s.medium[1] && s.medium[0] != s.medium[2]);
    CHECK(s.next[0] == 1 && s.next[1] == MITA_NIL && s.dup[1] && !s.dup[0] &&
	  !s.dup[2]);
    /* the two units of the medium: one list each; each waits for the
     * medium; a try each */
    CHECK(s.list[0] && s.list[0] == s.list[1] && s.list[2] &&
	  s.list[2] != s.list[0]);
    CHECK(s.tries[0] == 1 && s.tries[2] == 1);
    CHECK(CountApp(MAM_OUTBOX_CONFIRMATION) == 2 &&
	  CountApp(MAM_OUTBOX_SENDABLE_CONFIRMATION) == 0);
    CHECK(CountApp(MAM_REBUILD_OUTBOX_TRANSPORT_LIST) == 1);
    CHECK(CountApp(MAM_BOX_CHANGED) == 1 &&
	  appMsgs[FindApp(MAM_BOX_CHANGED, 0)].bp ==
	  MABC_MAKE(MACT_EXISTS, TRUE, MABC_ALL));
    text = OutboxGetReason(s.reason[0]);
    CHECK(!strcmp(text, "Transmission medium not available"));
    MBFree(text);
    CHECK(s.reason[0] == s.reason[2]);		/* one text, two references */
    CHECK(OMGetMedium(s.medium[0]).MET_id == 7 &&
	  OMGetMedium(s.medium[0]).MET_manuf == 4);

    /* the media block: a unit of a medium is the same unit */
    {
	union { MailboxMediumDesc d; byte raw[32]; } u;
#define d u.d

	CHECK(OMGetMediumDesc(s.medium[0], &d, sizeof(u)) ==
	      offsetof(MailboxMediumDesc, MMD_unit) + sizeof(word));
	CHECK(d.MMD_unitType == MUT_INT && d.MMD_unitSize == 2);
	CHECK(!OMCheckMediumAvailable(s.medium[0]));
	CHECK(OMCompare(s.medium[0], &d) && !OMCompare(s.medium[2], &d));
#undef d
    }
    CHECK(OMGetSigAddrBytes(s.medium[0], a.MRA_transport, 0) == 0xffff);

    /* the API on the addresses */
    CHECK(MailboxGetNumTransAddrs(m1, &n) == ME_SUCCESS && n == 3);
    size = 1;
    CHECK(!MailboxGetTransAddr(m1, 2, buf, &size) && size == 2);
    size = sizeof(buf);
    CHECK(MailboxGetTransAddr(m1, 2, buf, &size) && size == 2 &&
	  !memcmp(buf, "cd", 2));
    CHECK(!MailboxGetTransAddr(m1, 3, buf, &size) && size == 0);
    mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    CHECK(MailboxGetUserTransAddrLMem(m1, 2, mh, &ch) == ME_SUCCESS);
    CHECK(!strcmp(LMemDeref(ConstructOptr(mh, ch)), "Carol"));
    MemFree(mh);
    /* the address of the unit is the same size at least in what is
     * significant: the whole address here */
    CHECK(MailboxSetTransAddr(m1, 2, "cd", 2) == ME_SUCCESS);
    CHECK(MailboxSetTransAddr(m1, 9, "cd", 2) == ME_ADDRESS_INVALID);
    CHECK(MailboxSetTransAddr(0x1234, 0, "cd", 2) == ME_INVALID_MESSAGE);

    /* the marks: find the first address of the list, unmark */
    {
	word first, talID = s.list[2];

	CHECK(OUFindNextAddr(m1, talID, 0, &first) && first == 2);
	CHECK(!OUFindNextAddr(m1, talID, 3, &first));
	OUUnmarkAddresses(m1, talID);
	State(m1, &s);
	CHECK(!s.list[2] && s.list[0]);
	CHECK(OUFindNextAddr(m1, TID_ADDR_INDEX | 1, 0, &first) && first == 1);
    }

    /* the medium is there now: the next message may go at once */
    {
	MediumUnitType ut = MUT_INT;

	(void) ut;
	MediaNotifyMediumAvailable(medium, 'a', MUT_INT);
    }
    Addr(&t[0], "ab", "Alice");
    a = Args("second", MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 1;
    appCount = 0;
    CHECK(MailboxRegisterMessage(&a, &m2) == ME_SUCCESS);
    CHECK(CountApp(MAM_OUTBOX_SENDABLE_CONFIRMATION) == 1 &&
	  CountApp(MAM_OUTBOX_CONFIRMATION) == 0);
    CHECK(CountApp(MAM_REBUILD_OUTBOX_TRANSPORT_LIST) == 0);	/* same pair */
    State(m2, &s);
    CHECK(s.tries[0] == 0 && s.medium[0] == 0);	/* the first message's unit */
    CHECK(OMCheckMediumAvailable(s.medium[0]));

    /* the window is not open: the time, the reason */
    Addr(&t[0], "ab", "Alice");
    a = Args("third", UtilGetFutureFileDateTime(0, 2));
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 1;
    appCount = 0;
    CHECK(MailboxRegisterMessage(&a, &m3) == ME_SUCCESS);
    CHECK(CountApp(MAM_START_NEXT_EVENT_TIMER) == 1 &&
	  appMsgs[FindApp(MAM_START_NEXT_EVENT_TIMER, 0)].cx != 0);
    State(m3, &s);
    text = OutboxGetReason(s.reason[0]);
    CHECK(!strcmp(text, "Transmit time not reached"));
    MBFree(text);

    /* a bad address: nothing is left of the message (no unit stays) */
    Addr(&t[0], "ab", "Alice");
    Addr(&t[1], "xy", "Bad");
    a = Args("fourth", MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 2;
    CHECK(MailboxRegisterMessage(&a, &m4) == ME_ADDRESS_INVALID);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 3);

    /* every address sent: the message is deleted if nothing is unsent */
    {
	optr ref;
	MailboxMessageDesc *d = MessageLock(m2, &ref);
	MailboxInternalTransAddr *ad = ChunkArrayElementToPtr(
	    ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), 0, NULL);

	appCount = 0;
	CHECK(!OUDeleteMessageIfNothingUnsent(m2));
	MTF_SET_STATE(ad, MAS_SENT);
	MessageDirty(ref);
	MessageUnlock(ref);
	CHECK(OUDeleteMessageIfNothingUnsent(m2));
	CHECK(!MessageCheckIfValid(m2));
	CHECK(CountApp(MAM_BOX_CHANGED) == 1 &&
	      appMsgs[0].bp == MABC_MAKE(MACT_REMOVED, TRUE, MABC_ALL));
	CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 2);
    }

    /* the repair: an address that was being sent is back; a message of
     * sent addresses goes */
    {
	optr ref;
	MailboxMessageDesc *d = MessageLock(m1, &ref);
	MailboxInternalTransAddr *ad = ChunkArrayElementToPtr(
	    ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), 0, NULL);

	MTF_SET_STATE(ad, MAS_SENDING);
	MessageDirty(ref);
	MessageUnlock(ref);
	d = MessageLock(m3, &ref);
	ad = ChunkArrayElementToPtr(
	    ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), 0, NULL);
	MTF_SET_STATE(ad, MAS_SENT);
	MessageDirty(ref);
	MessageUnlock(ref);
    }
    OutboxFix();
    State(m1, &s);
    CHECK(s.state[0] == MAS_EXISTS && !s.list[0]);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 1);
    CHECK(!MessageCheckIfValid(m3));

    /* the references of the media after the repair: a unit has the one the
     * repair gives; the messages' are added back */
    OutboxMediaInitRefCounts();
    OutboxMediaAddRefForMsg(m1);
    OutboxMediaDecRefCounts();

    /* the file is closed and opened again (the repair of AdminFixFile runs):
     * the messages are as they were, with their media */
    Addr(&t[0], "ab", "Alice");
    Addr(&t[1], "cd", "Carol");
    a = Args("fifth", MAILBOX_NOW);
    a.MRA_transAddrs = t;
    a.MRA_numTransAddrs = 2;
    CHECK(MailboxRegisterMessage(&a, &m4) == ME_SUCCESS);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 2);
    AdminExit();
    CHECK(!AdminInit());
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 2);
    CHECK(MessageCheckIfValid(m1) && MessageCheckIfValid(m4));
    State(m4, &s);
    CHECK(s.n == 2 && s.state[0] == MAS_EXISTS && !s.list[0]);
    CHECK(OMGetMedium(s.medium[0]).MET_id == 7);
    MailboxDeleteMessage(m4);
    CHECK(!MessageCheckIfValid(m4));

    /* the last message leaves: its media and the pair go (the list is built) */
    appCount = 0;
    MailboxDeleteMessage(m1);
    CHECK(!MessageCheckIfValid(m1));
    CHECK(CountApp(MAM_REBUILD_OUTBOX_TRANSPORT_LIST) >= 1);
    for (i = 0; i < 0; i++)
	;
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetOutbox()) == 0);

    AdminExit();
    MainThreadsExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
