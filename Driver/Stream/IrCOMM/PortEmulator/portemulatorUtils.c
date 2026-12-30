/*
 * portemulatorUtils.c -- the port (there is one) and the driver's thread
 * (portemulatorUtils.asm).  Port32/ABI.md 13ii.
 *
 * The asm makes a thread of the process class IrCommProcessClass that
 * gets two messages: MSG_IRCOMM_SEND_DATA_NOW from the flush timer and
 * MSG_IRCOMM_DISCONNECT from the TinyTP callback.  Here the thread is a
 * plain thread that waits on a semaphore: the flush timer is the timeout
 * of the wait (one tick count, restarted by every V), the disconnect a
 * flag.  The thread ends with the connection (IrCommStopThread).
 */
#include "../ircommInt.h"

#define WF_EXIT		0x01
#define WF_DISCONNECT	0x02

static ThreadHandle threadHandle;	/* 0: none */
static SemaphoreHandle workSem;
static volatile word workFlags;
static volatile word threadRunning;	/* the thread has not returned */
static volatile word inWorker;		/* the thread does the disconnect */

/* UtilsGetPortData: the port; the passive flag is the unit's */
IrSerialPortData *UtilsGetPortData(word unit)
{
    if (unit & SERIAL_PASSIVE)
	irPort.ISPD_passive = SPS_PASSIVE;
    return &irPort;
}

static word TakeFlags(void)
{
    word f;

    ghal_crit_enter();
    f = workFlags;
    workFlags = 0;
    ghal_crit_leave();
    return f;
}

static void PostFlags(word f)
{
    ghal_crit_enter();
    workFlags |= f;
    ghal_crit_leave();
    if (workSem)
	ThreadVSem(workSem);
}

static word ThreadMain(word v)
{
    (void) v;
    for (;;) {
	SemaphoreError e;
	word f;

	if (irPort.ISPD_send & ICSF_TIMER)
	    e = ThreadPTimedSem(workSem, flushTime ? flushTime : 1);
	else
	    e = ThreadPSem(workSem);
	f = TakeFlags();
	if (f & WF_EXIT)
	    break;
	if (f & WF_DISCONNECT) {
	    inWorker = 1;
	    IrCommThreadDisconnectWork();
	    inWorker = 0;
	    continue;
	}
	if (e == SE_TIMEOUT)
	    PortEmulatorSendDataNow();	/* MSG_IRCOMM_SEND_DATA_NOW */
    }
    threadRunning = 0;
    return 0;
}

/* IrCommInitThread: the thread, unless it is there; 0 if made */
word IrCommInitThread(void)
{
    if (threadHandle)
	return 0;			/* already exists */
    /* one that is leaving first */
    while (threadRunning)
	TimerSleep(1);
    if (!workSem)
	workSem = ThreadAllocSem(0);
    workFlags = 0;
    threadRunning = 1;
    threadHandle = ThreadCreate(PRIORITY_STANDARD, 0, ThreadMain, 4096,
				GeodeGetProcessHandle());
    if (!threadHandle) {
	threadRunning = 0;
	return STREAM_CANNOT_ALLOC;
    }
    return 0;
}

/* IrCommStopThread: the thread ends (PortEmulatorDestroyQueue); the
 * caller waits for it unless it is the thread */
void IrCommStopThread(void)
{
    if (!threadHandle)
	return;
    threadHandle = 0;
    PostFlags(WF_EXIT);
    if (!inWorker)
	while (threadRunning)
	    TimerSleep(1);
}

/* the callback wants the streams destroyed (MSG_IRCOMM_DISCONNECT) */
void IrCommThreadDisconnect(void)
{
    if (threadHandle)
	PostFlags(WF_DISCONNECT);
}

/* the flush timer is started, restarted or stopped */
void IrCommThreadArm(void)
{
    if (threadHandle && workSem)
	ThreadVSem(workSem);
}

void IrCommUtilsExit(void)
{
    if (workSem) {
	ThreadFreeSem(workSem);
	workSem = 0;
    }
}
