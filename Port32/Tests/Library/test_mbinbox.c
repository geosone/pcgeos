/*
 * test_mbinbox.c -- the Inbox of the Mailbox library (Library/Mailbox/
 * Inbox, Port32/ABI.md 13gh): the token array of the applications (a
 * reference for each message), InboxMessageAdded by priority (emergency
 * and foreground messages go to the application, first class ones are
 * counted, urgent ones show the panel, third class wait), the
 * acknowledgement, the retargeting, the system's notifications, the name
 * of an application (IACP's answer is the test's), and a thread that
 * fetches messages through the transport driver dmtrans.  What goes to the
 * application object and the process is recorded here.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <lmem.h>
#include <file.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"
#include "mbgeosfile.h"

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
    return MBGExists(rel);
}

static void Remove(const char *rel)
{
    char path[300];

    Path(path, rel);
    remove(path);
}

/* what goes to the application object (MailboxAppMessage) */
static struct { word msg; dword cx, dx, bp; word flags; } appMsgs[64];
static int appCount;
/* what is queued to the process for the applications */
static MailboxMessage availableFor[16];
static GeodeToken availableApp[16];
static int availableCount;
static int outboxCancels, progressSetups;
static MemHandle serverBlock;		/* what InboxLocateServer finds */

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

void MainQueueSendAvailable(const SendMsgAvailableNotifParams *p)
{
    if (availableCount < 16) {
	availableFor[availableCount] = p->SMANP_message;
	availableApp[availableCount] = p->SMANP_destApp;
	availableCount++;
    }
}

GeodeHandle MainOwner(void)
{
    return GeodeGetProcessHandle();
}

MemHandle InboxLocateServer(const GeodeToken *token)
{
    (void) token;
    return serverBlock;
}

void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
    progressSetups++;
}

void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}

static MailboxRegisterMessageArgs Args(const char *app, word prio)
{
    MailboxRegisterMessageArgs a;

    memset(&a, 0, sizeof(a));
    a.MRA_bodyStorage.MS_id = 1;
    a.MRA_bodyStorage.MS_manuf = 4;
    a.MRA_bodyFormat.MDF_id = 1;
    a.MRA_bodyRef = "body";
    a.MRA_bodyRefLen = 5;
    a.MRA_summary = "Subject";
    memcpy(a.MRA_destApp.GT_chars, app, 4);
    a.MRA_destApp.GT_manufID = MANUFACTURER_ID_GEOWORKS;
    a.MRA_flags = prio << MMF_PRIORITY_OFFSET;
    a.MRA_startBound = MAILBOX_NOW;
    a.MRA_endBound = MAILBOX_ETERNITY;
    return a;
}

static MemHandle ServerFor(const char *path)
{
    MemHandle mh = MemAlloc(sizeof(PathName) + 64 + 8, HF_SWAPABLE,
			    HAF_STANDARD | HAF_ZERO_INIT);
    char *p = MemLock(mh);

    strcpy(p, path);
    MemUnlock(mh);
    return mh;
}

static int fcCalls;
static word fcLastType;
static void CountFileChange(word type, DiskHandle disk, dword id)
{
    (void) disk;
    (void) id;
    fcCalls++;
    fcLastType = type;
}

/* the ID of a directory (disk and ID as FileGetCurrentPathIDs gives them,
 * the first one): the standard path, or a directory in it */
static void PathIDOf(StandardPath sp, const char *sub, FilePathID *out)
{
    MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch;

    memset(out, 0, sizeof(*out));
    FilePushDir();
    FileSetStandardPath(sp);
    if (!sub || FileSetCurrentPath(0, sub)) {
	ch = FileGetCurrentPathIDs(blk);
	if (ch) {
	    MemLock(blk);
	    *out = *(FilePathID *) LMemDerefHandles(blk, ch);
	    MemUnlock(blk);
	}
    }
    FilePopDir();
    MemFree(blk);
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MailboxRegisterMessageArgs a;
    MailboxMessage m1, m2, m3, m4, m5;
    GeodeToken test, other, tok;
    MailboxMessageFlags fl;
    char name[64];
    int i, before;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBINBOXTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/MBDATA/dmbody.geo", dmbody_geode, dmbody_geode_size);
    Put("SYSTEM/MBTRANS/dmtrans.geo", dmtrans_geode, dmtrans_geode_size);
    Remove("WORLD/NEWER");
    Put("WORLD", NULL, 0);
    Put("WORLD/SUBAPPS", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("PRIVDATA/dmbody.deleted");
    Remove("PRIVDATA/dmtrans.deleted");
    Remove("PRIVDATA/dmtrans.retrieved");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    MainThreadsInit();
    CHECK(!AdminInit());
    CHECK(AdminGetInbox() != 0 && AdminGetAppTokens() != 0);
    /* the check timer: ten minutes */
    CHECK(CountApp(MAM_START_INBOX_CHECK_TIMER) == 1);
    CHECK(appMsgs[0].cx == 36000);

    memcpy(test.GT_chars, "TEST", 4);
    test.GT_manufID = MANUFACTURER_ID_GEOWORKS;
    memcpy(other.GT_chars, "OTHR", 4);
    other.GT_manufID = MANUFACTURER_ID_GEOWORKS;

    /* an emergency message: the application is told, the list is built
     * (a new application), the UI told */
    appCount = 0;
    a = Args("TEST", MMP_EMERGENCY);
    CHECK(MailboxRegisterMessage(&a, &m1) == ME_SUCCESS && m1);
    CHECK(CountApp(MAM_REBUILD_INBOX_APP_LIST) == 1);
    CHECK(CountApp(MAM_BOX_CHANGED) == 1);
    CHECK(availableCount == 1 && availableFor[0] == m1 &&
	  !memcmp(availableApp[0].GT_chars, "TEST", 4));
    CHECK(MailboxGetMessageFlags(m1, &fl) == ME_SUCCESS);

    /* a second one for the same application: no new list */
    appCount = 0;
    CHECK(MailboxRegisterMessage(&a, &m2) == ME_SUCCESS);
    CHECK(CountApp(MAM_REBUILD_INBOX_APP_LIST) == 0);
    CHECK(availableCount == 2);

    /* first class: counted, not told; third class: nothing; urgent: panel */
    a = Args("TEST", MMP_FIRST_CLASS);
    CHECK(MailboxRegisterMessage(&a, &m3) == ME_SUCCESS);
    CHECK(inboxNumFirstClassMessages == 1 && availableCount == 2);
    a = Args("TEST", MMP_THIRD_CLASS);
    CHECK(MailboxRegisterMessage(&a, &m4) == ME_SUCCESS);
    CHECK(availableCount == 2 && inboxNumFirstClassMessages == 1);
    appCount = 0;
    a = Args("TEST", MMP_URGENT);
    CHECK(MailboxRegisterMessage(&a, &m5) == ME_SUCCESS);
    CHECK(CountApp(MAM_DISPLAY_INBOX_PANEL) == 1 && availableCount == 2);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 5);

    /* the foreground application that is not asked gets first class ones
     * at once */
    InboxNotifyNewForegroundApp(0, ((word) 'T') | ((word) 'E' << 8),
				((word) 'S') | ((word) 'T' << 8),
				MANUFACTURER_ID_GEOWORKS);
    CHECK(!memcmp(&inboxFocusApp, &test, sizeof(test)));
    /* (the application loaded: interactible, do not notify the user) */
    appCount = 0;
    InboxNotifyAppLoaded(IACPSM_USER_INTERACTIBLE |
			 (IACPSF_MAILBOX_DONT_NOTIFY_USER << 8),
			 ((word) 'T') | ((word) 'E' << 8),
			 ((word) 'S') | ((word) 'T' << 8),
			 MANUFACTURER_ID_GEOWORKS);
    CHECK(CountApp(MAM_DISPLAY_INBOX_PANEL) == 1);	/* it has messages */
    before = availableCount;
    a = Args("TEST", MMP_FIRST_CLASS);
    CHECK(MailboxRegisterMessage(&a, &m1) == ME_SUCCESS);
    CHECK(availableCount == before + 1 && inboxNumFirstClassMessages == 2);
    /* one that is not loaded in a way that shows the user: no panel for an
     * application without messages */
    appCount = 0;
    InboxNotifyAppLoaded(IACPSM_USER_INTERACTIBLE, ((word) 'N') | ((word) 'O' << 8),
			 ((word) 'N') | ((word) 'E' << 8),
			 MANUFACTURER_ID_GEOWORKS);
    CHECK(CountApp(MAM_DISPLAY_INBOX_PANEL) == 0);
    /* not interactible: nothing */
    InboxNotifyAppLoaded(0, ((word) 'T') | ((word) 'E' << 8),
			 ((word) 'S') | ((word) 'T' << 8),
			 MANUFACTURER_ID_GEOWORKS);
    CHECK(CountApp(MAM_DISPLAY_INBOX_PANEL) == 0);

    /* the name of an application: IACP finds no server */
    CHECK(!IATGetAppName(&test, name, sizeof(name)));
    /* ... not asked again, though there is one now */
    serverBlock = ServerFor("C:\\APPS\\MYAPP.GEO");
    CHECK(!IATGetAppName(&test, name, sizeof(name)));
    MemFree(serverBlock);
    serverBlock = 0;
    /* the registry of the file change callbacks: a routine twice is one */
    UtilRegisterFileChangeCallback(CountFileChange);
    UtilRegisterFileChangeCallback(CountFileChange);
    UtilNotifyFileChange(7, 0, 0);
    CHECK(fcCalls == 1 && fcLastType == 7);

    /* a file created in an application directory, a directory added to a
     * standard path: the applications that were not found get another try */
    {
	static FilePathID appDir, subDir, docDir;
	word el;
	GeodeToken third;

	PathIDOf(SP_APPLICATION, NULL, &appDir);
	PathIDOf(SP_APPLICATION, "SUBAPPS", &subDir);
	PathIDOf(SP_DOCUMENT, NULL, &docDir);
	CHECK(appDir.FPID_id && subDir.FPID_id && docDir.FPID_id &&
	      subDir.FPID_id != appDir.FPID_id);
	IATRebuildDirTree(SP_APPLICATION);
	/* a file in a directory that is not one of the applications': no */
	InboxNotifyFileChange(MB_FCNT_CREATE, docDir.FPID_disk, docDir.FPID_id);
	serverBlock = ServerFor("C:\\APPS\\MYAPP.GEO");
	CHECK(!IATGetAppName(&test, name, sizeof(name)));
	MemFree(serverBlock);
	serverBlock = 0;
	/* another kind of change: no */
	InboxNotifyFileChange(FCNT_DELETE, appDir.FPID_disk, appDir.FPID_id);
	serverBlock = ServerFor("C:\\APPS\\MYAPP.GEO");
	CHECK(!IATGetAppName(&test, name, sizeof(name)));
	MemFree(serverBlock);
	serverBlock = 0;
	/* a file in a subdirectory of the application directory: yes */
	InboxNotifyFileChange(MB_FCNT_CREATE, subDir.FPID_disk, subDir.FPID_id);
	serverBlock = ServerFor("C:\\APPS\\MYAPP.GEO");
	CHECK(IATGetAppName(&test, name, sizeof(name)) &&
	      !strcmp(name, "MYAPP.GEO"));
	serverBlock = 0;
	/* a directory made after the tree was built is not in it until the
	 * tree is made again */
	Put("WORLD/NEWER", NULL, 0);
	PathIDOf(SP_APPLICATION, "NEWER", &subDir);
	memcpy(third.GT_chars, "THRD", 4);
	third.GT_manufID = MANUFACTURER_ID_GEOWORKS;
	IATEnsureTokenExists(&third);
	serverBlock = 0;
	CHECK(!IATGetAppName(&third, name, sizeof(name)));
	InboxNotifyFileChange(MB_FCNT_CREATE, subDir.FPID_disk, subDir.FPID_id);
	serverBlock = ServerFor("C:\\APPS\\THIRD.GEO");
	CHECK(!IATGetAppName(&third, name, sizeof(name)));
	MemFree(serverBlock);
	serverBlock = 0;
	/* a directory added to SP_APPLICATION (the notification's disk is the
	 * standard path): the tree is made again and the tokens tried again */
	InboxNotifyFileChange(MB_FCNT_ADD_SP_DIRECTORY, SP_APPLICATION, 0);
	serverBlock = ServerFor("C:\\APPS\\THIRD.GEO");
	CHECK(IATGetAppName(&third, name, sizeof(name)) &&
	      !strcmp(name, "THIRD.GEO"));
	serverBlock = 0;
	/* ... and the new directory is in the tree now */
	CHECK(IATFindTokenInArray(&third, &el));
	memcpy(third.GT_chars, "FRTH", 4);
	IATEnsureTokenExists(&third);
	CHECK(!IATGetAppName(&third, name, sizeof(name)));
	InboxNotifyFileChange(MB_FCNT_CREATE, subDir.FPID_disk, subDir.FPID_id);
	serverBlock = ServerFor("C:\\APPS\\FOURTH.GEO");
	CHECK(IATGetAppName(&third, name, sizeof(name)) &&
	      !strcmp(name, "FOURTH.GEO"));
	serverBlock = 0;
    }

    /* an application that was never asked */
    {
	word el;

	CHECK(!IATFindTokenInArray(&other, &el));
	IATEnsureTokenExists(&other);
	CHECK(IATFindTokenInArray(&other, &el));
	serverBlock = ServerFor("C:\\APPS\\OTHER.GEO");
	CHECK(IATGetAppName(&other, name, sizeof(name)) &&
	      !strcmp(name, "OTHER.GEO"));
	/* (the library frees the block of the server) */
	serverBlock = 0;
	/* ... and now it is remembered */
	CHECK(IATGetAppName(&other, name, sizeof(name)) &&
	      !strcmp(name, "OTHER.GEO"));
    }

    /* retarget a message to the other application: its references move */
    CHECK(MailboxGetDestApp(m5, &tok) == ME_SUCCESS &&
	  !memcmp(tok.GT_chars, "TEST", 4));
    InboxRetargetMessage(m5, &other);
    CHECK(MailboxGetDestApp(m5, &tok) == ME_SUCCESS &&
	  !memcmp(tok.GT_chars, "OTHR", 4));

    /* acknowledge: gone from the inbox, delivered, the UI told */
    appCount = 0;
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 6);
    MailboxAcknowledgeMessageReceipt(m2);
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 5);
    CHECK(CountApp(MAM_BOX_CHANGED) == 1 && appMsgs[0].bp == MABC_MAKE(MACT_REMOVED, 0, MABC_ALL));
    MailboxAcknowledgeMessageReceipt(m2);		/* not there any more */
    CHECK(DBQGetCount(MailboxGetAdminFile(), AdminGetInbox()) == 5);
    /* the last message of an application: the list is built again */
    appCount = 0;
    MailboxAcknowledgeMessageReceipt(m5);
    CHECK(CountApp(MAM_REBUILD_INBOX_APP_LIST) == 1);

    /* a binding of IACP for an alias token: the token gets an element */
    {
	word el;
	GeodeToken alias;

	memcpy(alias.GT_chars, "ALIA", 4);
	alias.GT_manufID = MANUFACTURER_ID_GENERIC;
	InboxNotifyNewIACPBinding(0, ((word) 'A') | ((word) 'L' << 8),
				  ((word) 'I') | ((word) 'A' << 8),
				  MANUFACTURER_ID_GENERIC);
	CHECK(IATFindTokenInArray(&alias, &el));
	InboxNotifyRemoveIACPBinding(0, ((word) 'A') | ((word) 'L' << 8),
				     ((word) 'I') | ((word) 'A' << 8),
				     MANUFACTURER_ID_GENERIC);
	CHECK(IATFindTokenInArray(&alias, &el));
    }

    /* a thread that fetches through the transport driver; one at a time
     * for the same transport, medium and option */
    {
	MailboxTransport tr;
	MediumType med;
	char path[300];
	ghal_file *f;

	tr.MT_id = 5;
	tr.MT_manuf = 4;
	med.MET_id = GMID_LOOPBACK;
	med.MET_manuf = MANUFACTURER_ID_GEOWORKS;
	MailboxRetrieveMessages(tr, med, 0);
	for (i = 0; i < 300; i++) {
	    if (ghal_fs_open(path, GHAL_FS_READ, &f) == GHAL_OK) {
		ghal_fs_close(f);
		break;
	    }
	    TimerSleep(2);
	}
	CHECK(Exists("PRIVDATA/dmtrans.retrieved"));
	for (i = 0; i < 300 && MainThreadCheckForThreads(); i++)
	    TimerSleep(2);
	CHECK(!MainThreadCheckForThreads());
    }

    InboxExit();
    CHECK(CountApp(MAM_STOP_INBOX_CHECK_TIMER) == 1);
    AdminExit();
    MainThreadsExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
