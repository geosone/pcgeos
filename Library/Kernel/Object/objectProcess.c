/*
 * objectProcess.c -- ProcessClass (after objectProcess.asm).
 *
 * A process is not an object in a chunk: messages to a process, its
 * threads or their queues reach the class the thread was attached with
 * (ThreadAttachToQueue), with pself NULL.  ProcessClass makes objects for
 * blocks the thread runs and frees them at the end of a block free.
 *
 * MSG_PROCESS_CREATE_EVENT_THREAD (and _WITH_OWNER, and
 * MSG_PROCESS_CREATE_UI_THREAD, which is the same) makes an event thread
 * of a class on a new queue with MSG_META_ATTACH on it, as
 * ProcessCreateEventThread(WithOwner) in objectProcess.asm.
 *
 * MSG_PROCESS_STARTUP_UI_THREAD makes the UI thread of a process with
 * ui-object resources (GenProcessClass at the attach); they are run by
 * the first thread until then (Port32: the asm left -2 in them).
 *
 * MSG_PROCESS_OBJ_BLOCK_DISCARD discards an object resource; its next
 * lock loads it again from the geode (GeodeReloadResource).
 *
 * MSG_PROCESS_CALL_ROUTINE calls a routine in the thread (Port32/ABI.md
 * section 7.7): routine(ax, bx, cx, dx, si, di) with the words of the
 * message, as the asm handed them over in registers.
 *
 * Not yet: the copy-chunk messages and VM blocks.
 */
#include "kernelC.h"
#include <vm.h>

#include <string.h>

/* MSG_PROCESS_INSTANTIATE (internal): ObjInstantiate for another thread */
static void ProcessInstantiate(void *pself, optr oself, Message m,
			       void *params, void *reply)
{
    struct { MemHandle block; ClassStruct *cls; } *p = params;

    (void) pself; (void) oself; (void) m;
    *(ChunkHandle *) reply = OptrToChunk(ObjInstantiate(p->block, p->cls));
}

static void ProcessInstantiateForThread(void *pself, optr oself, Message m,
					void *params, void *reply)
{
    (void) pself; (void) oself; (void) m;
    *(optr *) reply = ObjInstantiateForThread(0, *(ClassStruct **) params);
}

/* the end of ObjFreeObjBlock: the queue is through.  A block of a VM
 * file goes with its VM block (VMFree), as in the asm. */
static void ProcessFinalBlockFree(void *pself, optr oself, Message m,
				  void *params, void *reply)
{
    MemHandle mh = *(MemHandle *) params;
    Handle owner = HandleEntryOf(mh)->HE_owner;
    HandleEntry *he = HandleEntryPeek(owner);
    VMFileHandle file;

    (void) pself; (void) oself; (void) m; (void) reply;
    if (he && he->HE_type == SIG_VM) {
	VMBlockHandle vb = VMMemBlockToVMBlock(mh, &file);
	VMFree(file, vb);
	return;
    }
    MemFree(mh);
}

/* MSG_PROCESS_CALL_ROUTINE: the @stack parameters in declaration order
 * (section 5 of Port32/ABI.md) */
typedef void ProcessCalledRoutine(word ax, word bx, word cx, word dx,
				  word si, word di);

static void ProcessCallRoutine(void *pself, optr oself, Message m,
			       void *params, void *reply)
{
    struct {
	word di, si, dx, cx, bx, ax;
	void (*routine)();
    } *p = params;

    (void) pself; (void) oself; (void) m; (void) reply;
    if (p->routine)
	((ProcessCalledRoutine *) p->routine)(p->ax, p->bx, p->cx, p->dx,
					      p->si, p->di);
}

/* MSG_PROCESS_OBJ_BLOCK_DISCARD: an object resource of this geode that
 * no one uses (ProcessBlockDiscard) */
static void ProcessBlockDiscard(void *pself, optr oself, Message m,
				void *params, void *reply)
{
    MemHandle mh = *(MemHandle *) params;
    ObjLMemBlockHeader *h;

    (void) pself; (void) oself; (void) m; (void) reply;
    h = MemLock(mh);
    EC_CHECK(!(h->OLMBH_header.LMBH_flags & LMF_DUPLICATED),
	     CANNOT_DISCARD_DUPLICATED_BLOCK);
    EC_CHECK(h->OLMBH_header.LMBH_lmemType == LMEM_TYPE_OBJ_BLOCK,
	     CANNOT_DISCARD_NON_OBJ_BLOCK);
    EC_CHECK(h->OLMBH_inUseCount == 0, CANNOT_DISCARD_BLOCK_THAT_IS_IN_USE);
    EC_CHECK(GeodeHandleToResource(MemOwner(mh), mh) >= 2,
	     CANNOT_DISCARD_ALLOCATED_OBJ_BLOCK);
    MemUnlock(mh);
    MemDiscard(mh);
}

/* MSG_META_DETACH to a process: the thread exits once its queue is
 * through (MSG_PROCESS_EXIT, queued with the same parameters) */
static void ProcessDetach(void *pself, optr oself, Message m, void *params,
			  void *reply)
{
    struct { word callerID; optr ackOD; } p = { 0, 0 };

    (void) pself; (void) oself; (void) m; (void) reply;
    if (params)
	memcpy(&p, params, sizeof(p));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(KernelThisThread(), 0),
		 KMSG_PROCESS_EXIT, &p, sizeof(p), NULL, 0);
}

/* MSG_PROCESS_EXIT: ThreadDestroy(exit code, ack optr); the ack data the
 * asm kernel passed in SI is 0 (Port32: no registers) */
static void ProcessExit(void *pself, optr oself, Message m, void *params,
			void *reply)
{
    struct { word callerID; optr ackOD; } p = { 0, 0 };

    (void) pself; (void) oself; (void) m; (void) reply;
    if (params)
	memcpy(&p, params, sizeof(p));
    ThreadDestroy(p.callerID, p.ackOD, 0);
}

/* MSG_PROCESS_CREATE_EVENT_THREAD(_WITH_OWNER), MSG_PROCESS_CREATE_UI_THREAD:
 * an event thread of the class, owned by the caller's process (the
 * chunk half of the destination with _WITH_OWNER); the stack size 0 is
 * 512.  The reply is TRUE (carry) if it could not be made. */
static void ProcessCreateEventThread(void *pself, optr oself, Message m,
				     void *params, void *reply)
{
    struct {
	ThreadHandle *newThread;
	ClassStruct *cls;
	word stackSize;
    } *p = params;
    GeodeHandle owner;
    QueueHandle q;
    ThreadHandle th;

    (void) pself;
    owner = m == KMSG_PROCESS_CREATE_EVENT_THREAD_WITH_OWNER
	? (GeodeHandle) OptrToChunk(oself)
	: HandleEntryOf(KernelThisThread())->HE_owner;
    q = GeodeAllocQueue();
    HandleEntryOf(q)->HE_owner = owner;
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(q, 0), KMSG_META_ATTACH,
		 NULL, 0, NULL, 0);
    th = KernelEventThreadCreate(q, p->cls, PRIORITY_STANDARD,
				 p->stackSize ? p->stackSize : 512, owner);
    if (!th) {
	GeodeFreeQueue(q);
	if (reply)
	    *(Boolean *) reply = TRUE;
	return;
    }
    if (p->newThread)
	*p->newThread = th;
    if (reply)
	*(Boolean *) reply = FALSE;
    KernelThreadRun(th);
}

/* MSG_PROCESS_STARTUP_UI_THREAD (ProcessStartupUIThread): if the
 * process has ui-object resources, MSG_PROCESS_CREATE_UI_THREAD to itself
 * (GenProcessClass gives the stack size) makes its UI thread, which runs
 * them from then on (GC_uiThread).  The reply is TRUE (carry) if there
 * is none. */
static void ProcessStartupUIThread(void *pself, optr oself, Message m,
				   void *params, void *reply)
{
    GeodeHandle gh = GeodeGetProcessHandle();
    ThreadHandle first = ProcInfo(gh), ui = 0;
    Boolean failed = TRUE;

    (void) pself; (void) oself; (void) m; (void) params;
    if (GeodeSubstituteUIThread(gh, first, first)) {
	struct {
	    ThreadHandle *newThread;
	    ClassStruct *cls;
	    word stackSize;
	} p;

	p.newThread = &ui;
	p.cls = &ProcessClass;
	p.stackSize = 0;
	CObjMessageP(MF_CALL, ConstructOptr(gh, 0),
		     KMSG_PROCESS_CREATE_UI_THREAD, &p, sizeof(p),
		     &failed, sizeof(failed));
	if (!failed && ui) {
	    (void) GeodeSubstituteUIThread(gh, first, ui);
	    GeodeCoreOf(gh)->GC_uiThread = ui;
	} else
	    failed = TRUE;
    }
    if (reply)
	*(Boolean *) reply = failed;
}

static const Message processMessages[] = {
    KMSG_PROCESS_CREATE_UI_THREAD,
    KMSG_PROCESS_CREATE_EVENT_THREAD,
    KMSG_PROCESS_CREATE_EVENT_THREAD_WITH_OWNER,
    KMSG_PROCESS_INSTANTIATE,
    KMSG_PROCESS_FINAL_BLOCK_FREE,
    KMSG_PROCESS_CALL_ROUTINE,
    KMSG_PROCESS_INSTANTIATE_FOR_THREAD,
    KMSG_PROCESS_OBJ_BLOCK_DISCARD,
    KMSG_PROCESS_STARTUP_UI_THREAD,
    KMSG_META_DETACH,
    KMSG_PROCESS_EXIT
};

static GocMethodThunk *const processMethods[] = {
    ProcessCreateEventThread,
    ProcessCreateEventThread,
    ProcessCreateEventThread,
    ProcessInstantiate,
    ProcessFinalBlockFree,
    ProcessCallRoutine,
    ProcessInstantiateForThread,
    ProcessBlockDiscard,
    ProcessStartupUIThread,
    ProcessDetach,
    ProcessExit
};

ClassStruct ProcessClass = {
    &MetaClass,
    0,
    sizeof(processMessages) / sizeof(processMessages[0]),
    sizeof(ClassStruct *),
    NULL, NULL,
    CLASSF_NEVER_SAVED,
    2,						/* messages 8192-16383 */
    processMessages,
    (MessageMethod *const *) processMethods,
    NULL,
    NULL
};
