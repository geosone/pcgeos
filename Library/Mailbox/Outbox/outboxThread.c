/*
 * outboxThread.c -- after outboxThread.asm: the threads that transmit.  A
 * transmit thread has an OutboxThreadData in the table of Main (the
 * transport, the option, the medium it uses, its queue of messages, a
 * semaphore it blocks on until the medium is there or it is cancelled).
 * _TRANSMIT_THREADS_KEYED_BY_MEDIUM is FALSE: one thread for each
 * transport and option (and medium).
 */
#include "mailboxInt.h"

#define OUTBOX_TRANSMIT_STACK	8192

/*
 * OTCreateTransmitThread: the thread (the table is locked meanwhile: the
 * thread finds its data when it gets going) and its data.
 */
OutboxThreadData *OTCreateTransmitThread(word (*start)(word), word value)
{
    ThreadHandle th;
    OutboxThreadData *d;

    th = ThreadCreate(PRIORITY_STANDARD, value, start, OUTBOX_TRANSMIT_STACK,
		      MainOwner());
    if (!th)
	return NULL;
    d = (OutboxThreadData *) MainThreadCreate(th, MTT_TRANSMIT,
					      sizeof(OutboxThreadData));
    d->OTD_mediaSem = ThreadAllocSem(0);
    return d;
}

typedef struct {
    MailboxTransport	transport;
    word		transOption;
    word		medium;
    OutboxThreadData	*found;
} FindData;

static Boolean FindCallback(MainThreadData *t, void *data)
{
    FindData *f = data;
    OutboxThreadData *d = (OutboxThreadData *) t;

    if (t->MTD_type == MTT_TRANSMIT &&
	t->MTD_transport.MT_id == f->transport.MT_id &&
	t->MTD_transport.MT_manuf == f->transport.MT_manuf &&
	t->MTD_transOption == f->transOption && d->OTD_medium == f->medium) {
	f->found = d;
	return TRUE;
    }
    return FALSE;
}

/* OTFindThread: the data of the thread for the transport, option and
 * medium (the table stays locked, found or not) */
OutboxThreadData *OTFindThread(MailboxTransport transport, word transOption,
			       word medium)
{
    FindData f;

    f.transport = transport;
    f.transOption = transOption;
    f.medium = medium;
    f.found = NULL;
    MainThreadEnum(FindCallback, &f);
    return f.found;
}

VMBlockHandle OTCreateQueue(void)
{
    return MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
}

/* OTExitThread: the thread's queue and semaphore go with its data (the
 * table is locked and unlocked) */
void OTExitThread(OutboxThreadData *d, word *ackID, optr *ackOD)
{
    SemaphoreHandle sem = d->OTD_mediaSem;

    EC_ERROR_IF(d->OTD_meta.MTD_thread !=
		(ThreadHandle) ThreadGetInfo(0, TGIT_THREAD_HANDLE),
		DS_DI_NOT_DATA_FOR_CURRENT_THREAD);
    DBQDestroy(MailboxGetAdminFile(), d->OTD_dbq);
    d->OTD_mediaSem = 0;
    MainThreadDestroy(&d->OTD_meta, ackID, ackOD);
    if (sem)
	ThreadFreeSem(sem);
}

/* the cancel flag of the running thread; the thread can have the Outbox
 * (or Main) set it */
word *MailboxGetCancelFlag(void)
{
    MainThreadData *d = MainThreadFindCurrentThread();
    word *flag = d->MTD_cancelFlag;

    MainThreadUnlock();
    return flag;
}

/* the message to send when the thread is cancelled */
void MailboxSetCancelAction(optr dest, Message message)
{
    MainThreadData *d = MainThreadFindCurrentThread();

    d->MTD_cancelAction.AD_OD = dest;
    d->MTD_cancelAction.AD_message = message;
    MainThreadUnlock();
}

/* OTMaybeWakeup: a thread that waits for its medium is let go */
void OTMaybeWakeup(OutboxThreadData *d)
{
    word waiting = d->OTD_waiting;

    d->OTD_waiting = 0;
    if (waiting && d->OTD_mediaSem)
	ThreadVSem(d->OTD_mediaSem);
}

/* Main cancels a transmit thread: it wakes up */
void OutboxThreadCancel(MainThreadData *d)
{
    OTMaybeWakeup((OutboxThreadData *) d);
}
