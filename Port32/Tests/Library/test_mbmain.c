/*
 * test_mbmain.c -- Main of the Mailbox library (Library/Mailbox/Main,
 * Port32/ABI.md 13gf): the table of the transmit and receive threads
 * (find, enum, cancel, destroy), the count of the client threads of the
 * library entry, and the notifications of the system (SST_MEDIUM,
 * SST_MAILBOX) that the hooks queue to the process and that are
 * dispatched there: here the queue is a recorded list that the test
 * delivers itself.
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

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void Remove(const char *rel)
{
    char path[300];

    sprintf(path, "%s/%s", top, rel);
    remove(path);
}

/* what Main tells the other layers (their interim parts) */
static int inboxCalls[5];
static dword inboxArgs[5][4];
static int outboxCancels;
static int progressRemoved;
static optr progressGone;
static int appTold[2];
static struct {
    Boolean medium;
    byte data[64];
    word size;
} queued[8];
static int queuedCount;

#define INBOX(n) \
    void InboxNotify##n(dword ax, dword bx, dword cx, dword dx) \
    { \
	static int slot; \
	(void) slot; \
	inboxArgs[INBOX_##n][0] = ax; inboxArgs[INBOX_##n][1] = bx; \
	inboxArgs[INBOX_##n][2] = cx; inboxArgs[INBOX_##n][3] = dx; \
	inboxCalls[INBOX_##n]++; \
    }
enum { INBOX_AppLoaded, INBOX_AppNotLoaded, INBOX_NewForegroundApp,
       INBOX_NewIACPBinding, INBOX_RemoveIACPBinding };
INBOX(AppLoaded)
INBOX(AppNotLoaded)
INBOX(NewForegroundApp)
INBOX(NewIACPBinding)
INBOX(RemoveIACPBinding)

void OutboxThreadCancel(MainThreadData *d)
{
    (void) d;
    outboxCancels++;
}

void MainProgressBoxRemove(optr progress)
{
    progressRemoved++;
    progressGone = progress;
}

dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    (void) message; (void) cx; (void) dx; (void) bp; (void) flags;
    return 0;
}

void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
}

void MainTellApp(Boolean haveClients)
{
    appTold[haveClients ? 1 : 0]++;
}

void MainQueueNotify(Boolean medium, const void *params, word size)
{
    queued[queuedCount].medium = medium;
    memcpy(queued[queuedCount].data, params, size);
    queued[queuedCount].size = size;
    queuedCount++;
}

/* the process: deliver what is queued */
static void Deliver(void)
{
    int i;

    for (i = 0; i < queuedCount; i++) {
	if (queued[i].medium)
	    MainMediumNotifyDispatch((MediumNotifyParams *) queued[i].data);
	else
	    MainMailboxNotifyDispatch((MailboxNotifyParams *) queued[i].data);
    }
    queuedCount = 0;
}

static Boolean EnumCount(MainThreadData *d, void *data)
{
    (void) d;
    return ++*(int *) data == 2;
}

typedef struct {
    MainThreadData	meta;
    word		extra[6];	/* what a longer thread data has */
} LongData;

int main(int argc, char **argv)
{
    GeodeLoadError e;
    char *slash;
    MediumType loop = { GMID_LOOPBACK, MANUFACTURER_ID_GEOWORKS },
	       ir = { GMID_INFRARED, MANUFACTURER_ID_GEOWORKS };
    MainThreadData *a, *b;
    word cancelFlag = 0, ackID;
    optr ackOD;
    int n;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (slash)
	slash[1] = 0;
    else
	top[0] = 0;
    strcat(top, "MBMAINTOP");
    {
	char p[300];

	ghal_fs_mkdir(top);
	sprintf(p, "%s/PRIVDATA", top);
	ghal_fs_mkdir(p);
    }
    Remove("PRIVDATA/MAILBOX/Mbox Admin File");
    Remove("PRIVDATA/MAILBOX/Messages 0");
    Remove("geos.ini");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    AdminSemsInit();
    CHECK(!AdminInit());

    /* the table of threads */
    MainThreadsInit();
    CHECK(!MainThreadCheckForThreads());
    MainThreadLock();
    a = MainThreadCreate(1001, MTT_TRANSMIT, sizeof(MainThreadData));
    b = MainThreadCreate(1002, MTT_RECEIVE, sizeof(LongData));
    CHECK(a && b && a != b);
    CHECK(a->MTD_gen + 1 == b->MTD_gen);
    CHECK(a->MTD_type == MTT_TRANSMIT && b->MTD_type == MTT_RECEIVE);
    ((LongData *) b)->extra[5] = 77;
    MainThreadUnlock();
    CHECK(MainThreadCheckForThreads());
    CHECK(MainThreadFindByHandle(1002) == b);
    MainThreadUnlock();
    CHECK(MainThreadFindByHandle(555) == NULL);
    MainThreadUnlock();
    n = 0;
    MainThreadEnum(EnumCount, &n);
    MainThreadUnlock();
    CHECK(n == 2);

    /* cancel: the flag, the acknowledge once, the Outbox for transmitting */
    a = MainThreadFindByHandle(1001);
    a->MTD_cancelFlag = &cancelFlag;
    MainThreadCancel(a, 3, 42, ConstructOptr(7, 8));
    CHECK(cancelFlag == 3 && a->MTD_ackID == 42 && a->MTD_ackOD == ConstructOptr(7, 8));
    CHECK(outboxCancels == 1);
    MainThreadCancel(a, 4, 0, 0);
    CHECK(cancelFlag == 4 && a->MTD_ackID == 42 && outboxCancels == 2);
    MainThreadUnlock();
    b = MainThreadFindByHandle(1002);
    MainThreadCancel(b, 1, 5, 0);
    CHECK(outboxCancels == 2);	/* a receiving thread: no Outbox */
    MainThreadUnlock();

    /* destroy gives the acknowledge back and unlocks (the next find waits
     * for no one) */
    a = MainThreadFindByHandle(1001);
    a->MTD_progress = ConstructOptr(9, 1);
    MainThreadDestroy(a, &ackID, &ackOD);
    CHECK(ackID == 42 && ackOD == ConstructOptr(7, 8));
    CHECK(progressRemoved == 1 && progressGone == ConstructOptr(9, 1));
    CHECK(MainThreadFindByHandle(1001) == NULL);
    MainThreadUnlock();
    b = MainThreadFindByHandle(1002);
    CHECK(b && ((LongData *) b)->extra[5] == 77);
    MainThreadDestroy(b, &ackID, &ackOD);
    CHECK(ackOD == 0 && progressRemoved == 1);
    CHECK(!MainThreadCheckForThreads());
    MainThreadsExit();
    MainThreadsInit();	/* (a new session) */
    MainThreadLock();
    a = MainThreadCreate(ThreadGetInfo(0, TGIT_THREAD_HANDLE), MTT_RECEIVE,
			 sizeof(MainThreadData));
    MainThreadUnlock();
    CHECK(MainThreadFindCurrentThread() == a);
    MainThreadDestroy(a, &ackID, &ackOD);
    MainThreadsExit();

    /* the threads of the clients */
    CHECK(MainClientThreadEvent(LCT_NEW_CLIENT_THREAD, 1) == FALSE);
    CHECK(MainClientThreadEvent(LCT_NEW_CLIENT_THREAD, 1) == FALSE);
    CHECK(mainClientThreads == 2 && appTold[1] == 1 && appTold[0] == 0);
    CHECK(MainClientThreadEvent(LCT_CLIENT_THREAD_EXIT, 1) == FALSE);
    CHECK(appTold[0] == 0);
    CHECK(MainClientThreadEvent(LCT_CLIENT_THREAD_EXIT, 1) == FALSE);
    CHECK(mainClientThreads == 0 && appTold[0] == 1);
    CHECK(MainClientThreadEvent(LCT_DETACH, 1) == FALSE);

    /* the notifications: hooked into the system as the process does */
    CHECK(SysHookNotification(SST_MEDIUM, MainMediumNotify));
    CHECK(SysHookNotification(SST_MAILBOX, MainMailboxNotify));
    SysSendNotification(SST_MEDIUM, MESN_MEDIUM_AVAILABLE, MUT_NONE, 0,
			MANUFACTURER_ID_GEOWORKS, GMID_LOOPBACK);
    CHECK(queuedCount == 1 && queued[0].medium);
    CHECK(!MailboxCheckMediumAvailable(loop, 0, MUT_NONE));	/* not yet */
    Deliver();
    CHECK(MailboxCheckMediumAvailable(loop, 0, MUT_NONE));
    CHECK(!MailboxCheckMediumConnected(loop, 0, MUT_NONE));
    SysSendNotification(SST_MEDIUM, MESN_MEDIUM_CONNECTED, MUT_NONE, 0,
			MANUFACTURER_ID_GEOWORKS, GMID_LOOPBACK);
    Deliver();
    CHECK(MailboxCheckMediumConnected(loop, 0, MUT_NONE));
    SysSendNotification(SST_MEDIUM, MESN_MEDIUM_NOT_CONNECTED, MUT_NONE, 0,
			MANUFACTURER_ID_GEOWORKS, GMID_LOOPBACK);
    Deliver();
    CHECK(!MailboxCheckMediumConnected(loop, 0, MUT_NONE));

    /* a unit that is a block: the notification frees it after it is done */
    {
	MemHandle mh = MemAlloc(8, HF_SWAPABLE, HAF_STANDARD);

	strcpy(MemLock(mh), "COM1");
	MemUnlock(mh);
	SysSendNotification(SST_MEDIUM, MESN_MEDIUM_AVAILABLE | SNF_WORD2_MEM,
			    MUT_MEM_BLOCK, mh, MANUFACTURER_ID_GEOWORKS,
			    GMID_INFRARED);
	Deliver();
	{
	    MediumUnitType ut;
	    word unit = MailboxGetFirstMediumUnit(ir, &ut);

	    CHECK(ut == MUT_MEM_BLOCK && unit != 0);
	    CHECK(!strcmp(MemLock(unit), "COM1"));
	    MemUnlock(unit);
	    MemFree(unit);
	}
    }

    /* the mailbox's own */
    SysSendNotification(SST_MAILBOX, MSN_NEW_FOCUS_APP, 1, 2, 3, 4);
    SysSendNotification(SST_MAILBOX, MSN_APP_LOADED, 5, 6, 7, 8);
    CHECK(queuedCount == 2 && !queued[0].medium);
    Deliver();
    CHECK(inboxCalls[INBOX_NewForegroundApp] == 1 &&
	  inboxCalls[INBOX_AppLoaded] == 1);
    CHECK(inboxArgs[INBOX_NewForegroundApp][0] == 1 &&
	  inboxArgs[INBOX_NewForegroundApp][1] == 2 &&
	  inboxArgs[INBOX_NewForegroundApp][2] == 3 &&
	  inboxArgs[INBOX_NewForegroundApp][3] == 4);
    CHECK(inboxArgs[INBOX_AppLoaded][3] == 8);
    SysSendNotification(SST_MAILBOX, MSN_REMOVE_IACP_BINDING, 0, 0, 0, 9);
    SysSendNotification(SST_MAILBOX, MSN_NEW_IACP_BINDING, 0, 0, 0, 10);
    SysSendNotification(SST_MAILBOX, MSN_APP_NOT_LOADED, 0, 0, 0, 11);
    Deliver();
    CHECK(inboxArgs[INBOX_RemoveIACPBinding][3] == 9 &&
	  inboxArgs[INBOX_NewIACPBinding][3] == 10 &&
	  inboxArgs[INBOX_AppNotLoaded][3] == 11);
    SysUnhookNotification(SST_MEDIUM, MainMediumNotify);
    SysUnhookNotification(SST_MAILBOX, MainMailboxNotify);

    AdminExit();
    AdminSemsFree();
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
