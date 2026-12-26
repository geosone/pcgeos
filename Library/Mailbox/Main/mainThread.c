/*
 * mainThread.c -- after mainThread.asm: the table of the threads that
 * transmit or receive messages.  Each has a MainThreadData (the Inbox and
 * Outbox have longer ones that start with it); the Outbox looks the data
 * up by thread to find the cancel flag and the acknowledge to send.
 *
 * The 16-bit build keeps the data in a chunk array of the lmem resource
 * MainThreads (locked with MemPLock); here the table is one block of
 * pointers to the records and a semaphore that is taken by
 * MainThreadLock.  The Find, Enum and Destroy calls work as the asm's:
 * Find and Enum leave the table locked, Destroy unlocks.  The progress
 * box of a thread (MailboxReportProgress, MainThreadMessageProgressBox)
 * is of the UI layer.  Port32/ABI.md 13gf.
 */
#include <string.h>
#include "mailboxInt.h"

#ifdef GEOS_PORT32
#include <object.h>
#endif

static SemaphoreHandle threadSem;
static MainThreadData **threads;	/* MBAlloc'd, mtCount entries */
static word mtCount;
static word mtAllocated;
static word mtGeneration;

void MainThreadsInit(void)
{
    threadSem = ThreadAllocSem(1);
    threads = NULL;
    mtCount = mtAllocated = 0;
    mtGeneration = 0;
}

void MainThreadsExit(void)
{
    word i;

    for (i = 0; i < mtCount; i++)
	MBFree(threads[i]);
    if (threads)
	MBFree(threads);
    threads = NULL;
    mtCount = mtAllocated = 0;
    if (threadSem) {
	ThreadFreeSem(threadSem);
	threadSem = 0;
    }
}

void MainThreadLock(void)
{
    ThreadPSem(threadSem);
}

void MainThreadUnlock(void)
{
    ThreadVSem(threadSem);
}

/*
 * MainThreadCreate: add the data of a thread (the table is locked); the
 * data are `size' bytes, cleared, size at least that of MainThreadData.
 */
MainThreadData *MainThreadCreate(ThreadHandle thread, MainThreadType type,
				 word size)
{
    MainThreadData *d;

    EC_ERROR_IF(size < sizeof(MainThreadData), THREAD_DATA_TOO_SMALL);
    if (mtCount == mtAllocated) {
	word n = mtAllocated ? mtAllocated * 2 : 8;
	MainThreadData **t = MBRealloc(threads, n * sizeof(*t));

	if (!t)
	    return NULL;
	threads = t;
	mtAllocated = n;
    }
    d = MBAlloc(size);
    if (!d)
	return NULL;
    d->MTD_thread = thread;
    d->MTD_type = type;
    d->MTD_gen = mtGeneration++;
    threads[mtCount++] = d;
    return d;
}

/*
 * MainThreadEnum: call the callback with the data of each thread until it
 * returns TRUE.  The table stays locked.
 */
Boolean MainThreadEnum(Boolean (*callback)(MainThreadData *d, void *data),
		       void *data)
{
    word i;

    MainThreadLock();
    for (i = 0; i < mtCount; i++)
	if (callback(threads[i], data))
	    return TRUE;
    return FALSE;
}

/*
 * MainThreadFindByHandle: the data of the thread or NULL; the table stays
 * locked either way.
 */
MainThreadData *MainThreadFindByHandle(ThreadHandle thread)
{
    word i;

    MainThreadLock();
    for (i = 0; i < mtCount; i++)
	if (threads[i]->MTD_thread == thread)
	    return threads[i];
    return NULL;
}

/* MainThreadFindCurrentThread: the data of the running thread (locked) */
MainThreadData *MainThreadFindCurrentThread(void)
{
    MainThreadData *d = MainThreadFindByHandle(
	(ThreadHandle) ThreadGetInfo(0, TGIT_THREAD_HANDLE));

    EC_ERROR_IF(!d, CURRENT_THREAD_HAS_NO_THREAD_DATA);
    return d;
}

/*
 * MainThreadDestroy: remove the data of a thread (as found, the table is
 * locked) and unlock the table.  The place to send the acknowledge to is
 * returned for the caller; the thread's progress box goes (UI layer).
 */
void MainThreadDestroy(MainThreadData *d, word *ackID, optr *ackOD)
{
    word i;
    optr progress = d->MTD_progress;

    *ackID = d->MTD_ackID;
    *ackOD = d->MTD_ackOD;
    for (i = 0; i < mtCount; i++)
	if (threads[i] == d) {
	    memmove(&threads[i], &threads[i + 1],
		    (mtCount - i - 1) * sizeof(*threads));
	    mtCount--;
	    break;
	}
    MBFree(d);
    MainThreadUnlock();
    if (progress)
	MainProgressBoxRemove(progress);
}

/*
 * MainThreadCancel: set the cancel flag of the thread to `value' (what the
 * Outbox's cancel gives it), tell the object that wants to know and, for a
 * transmitting thread, the Outbox.  The first cancel keeps the place to
 * acknowledge to; no second one may bring another.
 */
void MainThreadCancel(MainThreadData *d, word value, word ackID, optr ackOD)
{
    if (!d->MTD_ackOD) {
	d->MTD_ackOD = ackOD;
	d->MTD_ackID = ackID;
    } else {
	EC_ERROR_IF(ackOD, MULTIPLE_ACK_ODS_FOR_THREAD);
    }
    if (d->MTD_cancelFlag)
	*d->MTD_cancelFlag = value;
    if (d->MTD_cancelAction.AD_OD) {
	struct { word cx; } p;

	p.cx = value;
	(void) CObjMessageP(MF_FORCE_QUEUE, d->MTD_cancelAction.AD_OD,
			    d->MTD_cancelAction.AD_message, &p, sizeof(p),
			    NULL, 0);
    }
    if (d->MTD_type == MTT_TRANSMIT)
	OutboxThreadCancel(d);
}

/* MainThreadCheckForThreads: are there threads that transmit or receive? */
Boolean MainThreadCheckForThreads(void)
{
    Boolean any;

    MainThreadLock();
    any = mtCount != 0;
    MainThreadUnlock();
    return any;
}
