/*
 * test_kernel_msg.c -- events, queues and messages of the C kernel
 * (Library/Kernel/Geodes/geodesEvent.c, Object/objectClass.c) with the
 * classes and objects of Goc/kmsg.goc.
 */
#include "kernelC.h"
#include "ghal.h"

#include <stdio.h>

Handle __goc_resource_handles[4];	/* the geode loader fills it */

extern ClassStruct KMsgProcessClass;
extern const GocResource __goc_resource_Objects, __goc_resource_Remote;
extern const ChunkHandle KButton, KRemote;
extern word kmsgAckCode;
extern optr kmsgAckCaller;

int KMsgLocal(optr button);
int KMsgRemote(optr proc, optr remote);
int KMsgTimer(optr proc);
int KMsgFlush(optr proc, optr other);

static word ProcessThread(word unused)
{
    (void) unused;
    ThreadAttachToQueue(GeodeAllocQueue(), &KMsgProcessClass);
    return 0;				/* not reached */
}

static ThreadHandle t2;

/* MSG_PROCESS_CALL_ROUTINE: the routine runs in the process thread with
 * the words of the message */
static word callArgs[6];
static ThreadHandle callThread;
static int calls;

static void Called(word ax, word bx, word cx, word dx, word si, word di)
{
    callArgs[0] = ax; callArgs[1] = bx; callArgs[2] = cx;
    callArgs[3] = dx; callArgs[4] = si; callArgs[5] = di;
    callThread = ThreadGetInfo(0, TGIT_THREAD_HANDLE);
    calls++;
}

static int CallRoutine(optr proc)
{
    struct {
	word di, si, dx, cx, bx, ax;
	void (*routine)();
    } p = { 6, 5, 4, 3, 2, 1, (void (*)()) Called };
    int fails = 0;

    (void) CObjMessageP(MF_CALL, proc, KMSG_PROCESS_CALL_ROUTINE, &p,
			sizeof(p), NULL, 0);
    if (calls != 1 || callArgs[0] != 1 || callArgs[1] != 2 ||
	callArgs[2] != 3 || callArgs[3] != 4 || callArgs[4] != 5 ||
	callArgs[5] != 6 || callThread != OptrToHandle(proc)) {
	fails++;
	printf("FAIL call routine: %d calls, ax %u di %u\n", calls,
	       callArgs[0], callArgs[5]);
    }
    p.ax = 9;
    (void) CObjMessageP(MF_FORCE_QUEUE, proc, KMSG_PROCESS_CALL_ROUTINE, &p,
			sizeof(p), NULL, 0);
    p.routine = NULL;			/* nothing to call: nothing happens */
    (void) CObjMessageP(MF_CALL, proc, KMSG_PROCESS_CALL_ROUTINE, &p,
			sizeof(p), NULL, 0);
    if (calls != 2 || callArgs[0] != 9) {
	fails++;
	printf("FAIL call routine queued: %d calls\n", calls);
    }
    return fails;
}

/* MF_CAN_DISCARD_IF_DESPERATE: with fewer than 200 handles left the
 * message is dropped (the asm's SendEvent: MESSAGE_NO_HANDLES), with
 * more, or without the flag, it goes on */
static int Desperate(optr proc)
{
    struct {
	word di, si, dx, cx, bx, ax;
	void (*routine)();
    } p = { 0, 0, 0, 0, 0, 7, (void (*)()) Called };
    int fails = 0, before = calls;
    dword dropped = kernelMessagesDiscarded;

    HandleSetLimit(HandleCountUsed() + 150);	/* nearly full */
    (void) CObjMessageP(MF_FORCE_QUEUE | MF_CAN_DISCARD_IF_DESPERATE, proc,
			KMSG_PROCESS_CALL_ROUTINE, &p, sizeof(p), NULL, 0);
    (void) CObjMessageP(MF_CALL | MF_CAN_DISCARD_IF_DESPERATE, proc,
			KMSG_PROCESS_CALL_ROUTINE, &p, sizeof(p), NULL, 0);
    TimerSleep(10);
    if (calls != before || kernelMessagesDiscarded != dropped + 2) {
	fails++;
	printf("FAIL desperate: %d calls run, %lu dropped\n", calls - before,
	       (unsigned long) (kernelMessagesDiscarded - dropped));
    }
    (void) CObjMessageP(MF_CALL, proc, KMSG_PROCESS_CALL_ROUTINE, &p,
			sizeof(p), NULL, 0);	/* no flag: goes on */
    if (calls != before + 1) {
	fails++;
	printf("FAIL desperate: a message without the flag was dropped\n");
    }
    HandleSetLimit(HandleCountUsed() + 400);	/* room enough */
    (void) CObjMessageP(MF_CALL | MF_CAN_DISCARD_IF_DESPERATE, proc,
			KMSG_PROCESS_CALL_ROUTINE, &p, sizeof(p), NULL, 0);
    HandleSetLimit(0);
    if (calls != before + 2 || kernelMessagesDiscarded != dropped + 2) {
	fails++;
	printf("FAIL desperate: a message with room was dropped\n");
    }
    return fails;
}
static word Quitter(word code)
{
    ThreadDestroy(code, ConstructOptr(t2, 0), 0x55);
    return 0;				/* not reached */
}

int main(void)
{
    ThreadHandle me;
    MemHandle objects, remote;
    int fails = 0;

    kernelCurrentGeode = 0x2340;
    me = KernelThreadInit(PRIORITY_STANDARD);
    KernelTimerInit();

    objects = LMemCreateResourceBlock(&__goc_resource_Objects, 0x2340,
				      HF_SWAPABLE, 0);
    remote = LMemCreateResourceBlock(&__goc_resource_Remote, 0x2340,
				     HF_SWAPABLE, 0);
    MemModifyOtherInfo(objects, me);	/* run by this thread */
    fails += KMsgLocal(ConstructOptr(objects, KButton));
    LMemValidate(objects);

    t2 = ThreadCreate(PRIORITY_LOW, 0, ProcessThread, 0, 0x2340);
    while (!ThreadGetInfo(t2, TGIT_QUEUE_HANDLE))
	TimerSleep(1);			/* let it attach (slow under QEMU) */
    MemModifyOtherInfo(remote, t2);
    fails += KMsgRemote(ConstructOptr(t2, 0), ConstructOptr(remote, KRemote));
    fails += KMsgTimer(ConstructOptr(t2, 0));
    fails += KMsgFlush(ConstructOptr(t2, 0), ConstructOptr(objects, KButton));
    fails += CallRoutine(ConstructOptr(t2, 0));
    fails += Desperate(ConstructOptr(t2, 0));
    LMemValidate(remote);

    /* ThreadDestroy acknowledges to the process thread */
    {
	ThreadHandle t3 = ThreadCreate(PRIORITY_STANDARD, 77, Quitter, 0,
				       0x2340);
	TimerSleep(10);
	if (!(kmsgAckCode == 77 &&
	      kmsgAckCaller == ConstructOptr(t3, 0x55))) {
	    fails++;
	    printf("FAIL ack: %u\n", kmsgAckCode);
	}
    }
    if (kernelEventsDropped) {
	fails++;
	printf("FAIL events dropped\n");
    }

    KernelTimerExit();
    printf("%s: %s: %d failure(s)\n", ghal_host_name(),
	   fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
