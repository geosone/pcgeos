/*
 * inboxFetch.c -- after inboxFetch.asm: threads that fetch messages from a
 * transport (a transport that can: MBTC_MESSAGE_RETRIEVE, DR_MBTD_
 * RETRIEVE_MESSAGES).  For each transport, medium and option there is one
 * thread at a time: the table of Main knows them (MTT_RECEIVE).  The
 * thread loads the driver, asks it to retrieve (it reports progress and
 * checks the cancel flag with the calls of the library), and goes.  A
 * transport driver's own thread registers itself with
 * MailboxRegisterReceiptThread (a progress box of the UI layer, interim
 * MainProgressBoxSetup).  Port32/ABI.md 13gh.
 */
#include "mailboxInt.h"
#include <thread.h>
#include <string.h>
#include <geosdriver.h>

typedef struct FetchJob {
    struct FetchJob	*next;
    word		id;
    MailboxTransport	transport;
    MediumType		medium;
    word		transOption;
} FetchJob;

static FetchJob *jobs;
static word nextJob = 1;
static SemaphoreHandle jobSem;

static void JobLock(void)
{
    if (!jobSem) {
	/* made by the first caller (one thread at a time: the table of
	 * Main is locked then) */
	jobSem = ThreadAllocSem(1);
    }
    ThreadPSem(jobSem);
}

static Boolean FindReceiveThread(MainThreadData *d, void *data)
{
    FetchJob *j = data;
    InboxThreadData *t = (InboxThreadData *) d;

    return d->MTD_type == MTT_RECEIVE &&
	   !memcmp(&d->MTD_transport, &j->transport, sizeof(j->transport)) &&
	   !memcmp(&t->ITD_medium, &j->medium, sizeof(j->medium)) &&
	   d->MTD_transOption == j->transOption;
}

static word FetchMain(word id)
{
    FetchJob *j, **p;
    MainThreadData *d;
    word cancelFlag = 0, ackID;
    optr ackOD;
    GeodeLoadError err;
    GeodeHandle drv = 0;
    Boolean loaded;

    JobLock();
    for (p = &jobs; (j = *p) && j->id != id; p = &j->next)
	;
    *p = j->next;
    ThreadVSem(jobSem);

    d = MainThreadFindCurrentThread();
    d->MTD_cancelFlag = &cancelFlag;
    MainThreadUnlock();

    loaded = !MailboxLoadTransportDriverByToken(
	MailboxMakeToken(j->transport.MT_id, j->transport.MT_manuf), &err,
	&drv);
    if (loaded) {
	MBTDInfoC *info = (MBTDInfoC *) GeodeInfoDriver(drv);

	if (info->MBTDI_capabilities & MBTC_MESSAGE_RETRIEVE) {
	    DriverRegs regs;

	    memset(&regs, 0, sizeof(regs));
	    regs.DR_cx = j->medium.MET_manuf;
	    regs.DR_dx = j->medium.MET_id;
	    regs.DR_ax = j->transOption;
	    DriverCall(&info->MBTDI_common, DR_MBTD_RETRIEVE_MESSAGES, &regs);
	}
    }
    MBFree(j);
    d = MainThreadFindCurrentThread();
    MainThreadDestroy(d, &ackID, &ackOD);
    if (loaded)
	MailboxFreeDriver(drv);
    return 0;
}

/*
 * MailboxRetrieveMessages: have the transport fetch messages for the
 * medium, unless a thread already does that for these three
 */
void MailboxRetrieveMessages(MailboxTransport transport, MediumType medium,
			     word transOption)
{
    FetchJob *j = MBAlloc(sizeof(FetchJob));
    ThreadHandle th;

    if (!j)
	return;
    j->transport = transport;
    j->medium = medium;
    j->transOption = transOption;
    if (MainThreadEnum(FindReceiveThread, j)) {	/* locks the table */
	MBFree(j);
	MainThreadUnlock();
	return;
    }
    JobLock();
    j->id = nextJob++;
    j->next = jobs;
    jobs = j;
    ThreadVSem(jobSem);
    th = ThreadCreate(PRIORITY_STANDARD, j->id, FetchMain,
		      INBOX_RETRIEVE_STACK_SIZE, MainOwner());
    if (!th) {
	JobLock();
	jobs = j->next;
	ThreadVSem(jobSem);
	MBFree(j);
    } else {
	InboxThreadData *t = (InboxThreadData *)
	    MainThreadCreate(th, MTT_RECEIVE, sizeof(InboxThreadData));

	t->ITD_meta.MTD_transport = transport;
	t->ITD_meta.MTD_transOption = transOption;
	t->ITD_medium = medium;
    }
    MainThreadUnlock();
}

/*
 * MailboxRegisterReceiptThread: a thread of a transport driver that
 * receives (not one of ours) makes itself known: the cancel flag it checks
 * and, with a progress box (MPBSetup of the UI layer, interim), what the
 * box shows
 */
void MailboxRegisterReceiptThread(word *cancelFlag, optr progressBox)
{
    ThreadHandle th = (ThreadHandle) ThreadGetInfo(0, TGIT_THREAD_HANDLE);
    MainThreadData *d = MainThreadFindByHandle(th);

    if (!d)
	d = MainThreadCreate(th, MTT_RECEIVE, sizeof(InboxThreadData));
    d->MTD_cancelFlag = cancelFlag;
    d->MTD_progress = progressBox;
    if (progressBox)
	MainProgressBoxSetup(progressBox, th, d->MTD_gen);
    MainThreadUnlock();
}

void MailboxUnregisterReceiptThread(void)
{
    word ackID;
    optr ackOD;

    MainThreadDestroy(MainThreadFindCurrentThread(), &ackID, &ackOD);
}
