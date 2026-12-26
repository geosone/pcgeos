/*
 * adminCode.c -- after adminCode.asm, adminC.asm: the admin file's
 * handle, the map block and what the other parts ask of it.
 */
#include "mailboxInt.h"

/* dgroup of adminVariable.def */
VMFileHandle adminFile;			/* the admin file, 0 until it is ready */
VMBlockHandle adminMap;			/* its map block */
word adminAutoDeliveryTimeout;		/* ticks */
VMFileHandle adminInitFile;		/* the file while AdminInit runs */
ThreadHandle adminInitThread;		/* the thread that runs it */
static SemaphoreHandle adminFileSem;	/* one at a time through the wait */
static SemaphoreHandle adminReadySem;	/* V'd when adminFile is set */

/* AdminSemsInit: the semaphores (once; AdminInit calls it) */
void AdminSemsInit(void)
{
    if (!adminFileSem) {
	adminFileSem = ThreadAllocSem(1);
	adminReadySem = ThreadAllocSem(0);
    }
}

/* AdminSemsFree: the end of the session */
void AdminSemsFree(void)
{
    if (adminFileSem) {
	ThreadFreeSem(adminFileSem);
	ThreadFreeSem(adminReadySem);
	adminFileSem = adminReadySem = 0;
    }
}

/* AdminReady: AdminInit is through; the threads that wait can go on */
void AdminReady(void)
{
    ThreadVSem(adminReadySem);
}

/*
 * MailboxGetAdminFile: the handle of the admin file.  The thread that runs
 * AdminInit gets the file as it is then; the others wait until it is
 * ready (the asm blocked on a queue of dgroup).
 */
VMFileHandle MailboxGetAdminFile(void)
{
    VMFileHandle f;

    if (!adminFile && ThreadGetInfo(0, TGIT_THREAD_HANDLE) == adminInitThread) {
	EC_ERROR_IF(!adminInitFile, ADMIN_FILE_NOT_OPEN_YET);
	return adminInitFile;
    }
    ThreadPSem(adminFileSem);
    if (!adminFile) {
	/* wait for the end of AdminInit; the baton goes on for the next */
	ThreadVSem(adminFileSem);
	ThreadPSem(adminReadySem);
	ThreadVSem(adminReadySem);
	ThreadPSem(adminFileSem);
    }
    f = adminFile;
    ThreadVSem(adminFileSem);
    return f;
}

/*
 * AdminLockMap: lock the admin file's map block; *mh is for VMDirty and
 * VMUnlock.
 */
AdminMapBlock *AdminLockMap(MemHandle *mh)
{
    VMFileHandle f = MailboxGetAdminFile();
    VMBlockHandle map = VMGetMapBlock(f);
    VMInfoStruct info;

#if ERROR_CHECK
    EC_ERROR_IF(!VMInfo(f, map, &info) || info.userId != MBVMID_MAP_BLOCK,
		ADMIN_MAP_BLOCK_NOT_VALID);
#else
    (void) info;
#endif
    return VMLock(f, map, mh);
}

/* a word of the map block, by offset */
static word GetMapWord(word offset)
{
    MemHandle mh;
    word v;
    AdminMapBlock *m = AdminLockMap(&mh);

    v = *(word *) ((byte *) m + offset);
    VMUnlock(mh);
    return v;
}

#define GET(field)	GetMapWord((word) offsetof(AdminMapBlock, field))

/* the end of the session: the admin file is closed */
void AdminExit(void)
{
    VMFileHandle f = adminFile;

    MailboxAppMessage(MAM_STOP_ADMIN_FILE_UPDATE_TIMER, 0, 0, 0, 0);
    adminFile = 0;
    if (f)
	VMClose(f, FALSE);
}

word AdminGetInbox(void)		{ return GET(AMB_inbox); }
word AdminGetOutbox(void)		{ return GET(AMB_outbox); }
DMapHandle AdminGetDataDriverMap(void)	{ return GET(AMB_dataMap); }
DMapHandle AdminGetTransportDriverMap(void) { return GET(AMB_transMap); }
word AdminGetVMStore(void)		{ return GET(AMB_vmStore); }
word AdminGetOutboxMedia(void)		{ return GET(AMB_outboxMedia); }
word AdminGetAppTokens(void)		{ return GET(AMB_appTokens); }
word AdminGetReasons(void)		{ return GET(AMB_outboxReasons); }
word AdminGetMediaStatusMap(void)	{ return GET(AMB_media); }
word AdminGetMediaTransportMap(void)	{ return GET(AMB_mediaTrans); }

/*
 * AdminAllocTALID: the next transport address list ID (1..0x7fff, then
 * round again; 0 is never given).
 */
word AdminAllocTALID(void)
{
    MemHandle mh;
    AdminMapBlock *m = AdminLockMap(&mh);
    word id = m->AMB_nextTALID, next = (word) ((id + 1) & TID_NUMBER);

    if (!next)
	next = 1;
    m->AMB_nextTALID = next;
    VMDirty(mh);
    VMUnlock(mh);
    return id;
}

/* ticks to wait before delivering a message nobody answered */
word AdminGetAutoDeliveryTimeout(void)
{
    return adminAutoDeliveryTimeout;
}
