/*
 * test_mbtranswin.c -- the transmission windows of the Mailbox library
 * (Library/Mailbox/Inbox/inboxTransWin.c, Outbox/outboxTransWin.c,
 * Port32/ABI.md 13go): the callbacks of the application object's
 * next-event timer.  A window that is not open (or not closed) yet gives
 * the time of the next event and tells nobody; one that has closed (or
 * opened with a medium that is there) marks the message and tells the
 * application object once, per address of a list for the outbox; the
 * reference the object is given is the object's to let go of.  The
 * admin file's update timer is started at AdminInit.  What goes to the
 * application object is recorded here.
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

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s/%s", top, rel);
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    ghal_fs_close(f);
}

static void Remove(const char *rel)
{
    char path[300];

    sprintf(path, "%s/%s", top, rel);
    remove(path);
}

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

void MainQueueSendAvailable(const SendMsgAvailableNotifParams *p)
{
    (void) p;
}

GeodeHandle MainOwner(void)
{
    return GeodeGetProcessHandle();
}

MemHandle InboxLocateServer(const GeodeToken *token)
{
    (void) token;
    return 0;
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

static MailboxRegisterMessageArgs OutArgs(const char *summary,
					  FileDateAndTime start,
					  FileDateAndTime end)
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
    a.MRA_endBound = end;
    return a;
}

static MailboxRegisterMessageArgs InArgs(FileDateAndTime end)
{
    MailboxRegisterMessageArgs a;

    memset(&a, 0, sizeof(a));
    a.MRA_bodyStorage.MS_id = 1;
    a.MRA_bodyStorage.MS_manuf = 4;
    a.MRA_bodyFormat.MDF_id = 1;
    a.MRA_bodyRef = "body";
    a.MRA_bodyRefLen = 5;
    a.MRA_summary = "Subject";
    memcpy(a.MRA_destApp.GT_chars, "TEST", 4);
    a.MRA_destApp.GT_manufID = MANUFACTURER_ID_GEOWORKS;
    a.MRA_flags = MMP_THIRD_CLASS << MMF_PRIORITY_OFFSET;
    a.MRA_startBound = MAILBOX_NOW;
    a.MRA_endBound = end;
    return a;
}

static dword Now(void)
{
    TimerFileDateTime t = TimerGetFileDateTime();

    return ((dword) t.TFDT_fileTime << 16) | t.TFDT_fileDate;
}

static word MsgFlags(MailboxMessage m)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(m, &ref);
    word f = d->MMD_flags;

    MessageUnlock(ref);
    return f;
}

/* one pass of the timer's callbacks at the time `at' */
static dword Pass(dword at)
{
    MailboxEventData e;
    VMFileHandle file = MailboxGetAdminFile();

    e.MED_currentTime = at;
    e.MED_nextEventTime = (dword) MAILBOX_ETERNITY;
    appCount = 0;
    DBQEnum(file, AdminGetOutbox(), OutboxDoEvent, &e);
    DBQEnum(file, AdminGetInbox(), InboxDoEvent, &e);
    return e.MED_nextEventTime;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MailboxRegisterMessageArgs a;
    MailboxMessage out, in;
    MailboxTransAddr t[2];
    MediumType medium;
    dword now, soon, later, next;
    word tal;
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
    strcat(top, "MBTRANSWINTOP");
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
    appCount = 0;
    CHECK(!AdminInit());
    /* the two timers of the application object: the inbox is checked every
     * ten minutes, the admin file updated every three */
    CHECK(CountApp(MAM_START_INBOX_CHECK_TIMER) == 1);
    CHECK(CountApp(MAM_START_ADMIN_FILE_UPDATE_TIMER) == 1 &&
	  appMsgs[FindApp(MAM_START_ADMIN_FILE_UPDATE_TIMER, 0)].cx == 3 * 3600);

    medium.MET_id = 7;
    medium.MET_manuf = 4;
    MediaNotifyMediumAvailable(medium, 'a', MUT_INT);

    now = Now();
    soon = UtilGetFutureFileDateTime(0, 1);		/* an hour */
    later = UtilGetFutureFileDateTime(0, 3);		/* three hours */

    /* the inbox: the window closes in an hour */
    a = InArgs(soon);
    CHECK(MailboxRegisterMessage(&a, &in) == ME_SUCCESS && in);
    next = Pass(now);
    CHECK(next == soon && appCount == 0);
    CHECK(!(MsgFlags(in) & MIMF_NOTIFIED_TRANS_WIN_CLOSE));
    /* it has closed: the application object is told once, with a reference */
    next = Pass(later);
    CHECK(CountApp(MAM_INBOX_NOTIFY_TRANS_WIN_CLOSE) == 1);
    i = FindApp(MAM_INBOX_NOTIFY_TRANS_WIN_CLOSE, 0);
    CHECK(i >= 0 && ((appMsgs[i].cx << 16) | appMsgs[i].dx) == in);
    CHECK(MsgFlags(in) & MIMF_NOTIFIED_TRANS_WIN_CLOSE);
    CHECK(MsgFlags(in) & MIMF_NOTIFIED);
    CHECK(next == (dword) MAILBOX_ETERNITY);
    DBQDelRef(MailboxGetAdminFile(), in);	/* the object's */
    Pass(later);
    CHECK(appCount == 0);

    /* the outbox: the window opens in an hour, closes in three */
    {
	MailboxMessage m;

	t[0].MTA_transAddr = "ab";
	t[0].MTA_transAddrLen = 2;
	t[0].MTA_userTransAddr = "Alice";
	a = OutArgs("win", soon, later);
	a.MRA_transAddrs = t;
	a.MRA_numTransAddrs = 1;
	appCount = 0;
	CHECK(MailboxRegisterMessage(&a, &m) == ME_SUCCESS && m);
	out = m;
	/* (the registration asked for the timers: both times) */
	CHECK(CountApp(MAM_START_NEXT_EVENT_TIMER) >= 1);
	/* the address waits behind a confirmation; "later" lets it go */
	i = FindApp(MAM_OUTBOX_CONFIRMATION, 0);
	CHECK(i >= 0 && appMsgs[i].bp);
	if (i >= 0)
	    OUUnmarkAddresses(out, (word) appMsgs[i].bp);
    }
    next = Pass(now);
    CHECK(next == soon && appCount == 0);
    CHECK(!(MsgFlags(out) & MIMF_NOTIFIED_TRANS_WIN_OPEN));
    /* open: the medium is there for the address: told, a list for it */
    next = Pass(soon);
    CHECK(CountApp(MAM_DISMISS_CONFIRM_BOXES) == 1);
    CHECK(CountApp(MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN) == 1);
    i = FindApp(MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN, 0);
    CHECK(i >= 0 && ((appMsgs[i].cx << 16) | appMsgs[i].dx) == out &&
	  appMsgs[i].bp != 0 && (appMsgs[i].flags & MAPP_FORCE_QUEUE));
    CHECK(MsgFlags(out) & MIMF_NOTIFIED_TRANS_WIN_OPEN);
    CHECK(!(MsgFlags(out) & MIMF_NOTIFIED_TRANS_WIN_CLOSE));
    CHECK(next == later);
    tal = (word) appMsgs[i].bp;
    DBQDelRef(MailboxGetAdminFile(), out);
    /* once only */
    Pass(soon);
    CHECK(CountApp(MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN) == 0);
    /* the user answers "later" again */
    OUUnmarkAddresses(out, tal);
    /* closed: told again (for the addresses that wait), both flags set */
    next = Pass(later);
    CHECK(CountApp(MAM_DISMISS_CONFIRM_BOXES) == 1);
    CHECK(CountApp(MAM_OUTBOX_NOTIFY_TRANS_WIN_CLOSE) == 1);
    CHECK(MsgFlags(out) & MIMF_NOTIFIED_TRANS_WIN_CLOSE);
    CHECK(next == (dword) MAILBOX_ETERNITY);
    DBQDelRef(MailboxGetAdminFile(), out);
    Pass(later);
    CHECK(appCount == 0);

    MailboxDeleteMessage(out);
    MailboxDeleteMessage(in);
    AdminExit();
    MainThreadsExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
