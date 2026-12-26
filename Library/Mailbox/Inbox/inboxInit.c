/*
 * inboxInit.c -- after inboxInit.asm: the inbox's queue and token block
 * made with a new admin file, the start of every session, the repair of a
 * file after a crash.  Port32/ABI.md 13gh.
 *
 * The token block is an lmem block of the admin file with two chunks: the
 * element array of the applications (InboxAppData) and the name array; the
 * header has room for the two roots of the trees of the application
 * directories of the 16-bit build (they live in memory here:
 * _HAS_SWAP_SPACE; no tree yet, 13gh).
 */
#include "mailboxInt.h"
#include <initfile.h>

#define TOKEN_HEADER_SIZE	(sizeof(LMemBlockHeader) + 2 * sizeof(word))

/* InboxCreate: the inbox queue (its add routine is InboxMessageAdded) and
 * the token block; *appTokens is the block */
word InboxCreate(word *appTokens)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle queue, b;
    MemHandle mh;
    LMemBlockHeader *h;
    ChunkHandle ch;

    DBQRegisterRoutine(MBDBQR_INBOX_ADD, (void *) InboxMessageAdded);
    queue = MessageCreateQueue(MBDBQR_INBOX_ADD);
    b = VMAllocLMem(file, LMEM_TYPE_GENERAL, TOKEN_HEADER_SIZE);
    h = VMLock(file, b, &mh);
    ch = ElementArrayCreate(mh, sizeof(InboxAppData), 0, 0);
    EC_ERROR_IF(ch != h->LMBH_offset, INBOX_APP_TOKEN_MAP_NOT_FIRST_CHUNK);
    ch = NameArrayCreate(mh, 0, 0, 0);
    EC_ERROR_IF(ch != ((LMemBlockHeader *) MemDeref(mh))->LMBH_offset + 2,
		INBOX_APP_NAME_ARRAY_NOT_SECOND_CHUNK);
    VMDirty(mh);
    VMUnlock(mh);
    VMModifyUserID(file, b, MBVMID_APP_TOKENS);
    *appTokens = b;
    return queue;
}

/*
 * InboxInit: every session: the trees of the application directories (no
 * tree yet), the registration of the add routine and the timer that has the
 * inbox checked (the ini file's mailbox/inboxCheckPeriod, minutes, 1 to
 * 18; 10 if there is none)
 */
void InboxInit(void)
{
    word minutes;

    DBQRegisterRoutine(MBDBQR_INBOX_ADD, (void *) InboxMessageAdded);
    IATRebuildDirTree(SP_APPLICATION);
    IATRebuildDirTree(SP_SYS_APPLICATION);
    if (InitFileReadInteger("mailbox", "inboxCheckPeriod", &minutes))
	minutes = INBOX_CHECK_DEFAULT_PERIOD;
    if (minutes > 0xffff / 3600)
	minutes = 0xffff / 3600;
    if (minutes < INBOX_CHECK_MIN_PERIOD)
	minutes = INBOX_CHECK_MIN_PERIOD;
    MailboxAppMessage(MAM_START_INBOX_CHECK_TIMER, (word) (minutes * 3600), 0,
		      0, 0);
}

void InboxExit(void)
{
    MailboxAppMessage(MAM_STOP_INBOX_CHECK_TIMER, 0, 0, 0, 0);
}

/* the interim of the tree of the application directories */
void IATRebuildDirTree(StandardPath sp)
{
    (void) sp;
}

/*
 * InboxFix: after a crash: the arrays of the token block are repaired and
 * the messages whose bodies are gone are removed
 */
void InboxFix(void)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle inbox = AdminGetInbox();
    dword i = 0;

    UtilFixTwoChunkArraysInBlock(file, AdminGetAppTokens());
    for (;;) {
	DBGroupAndItem msg = DBQGetItemNoRef(file, inbox, i);

	if (!msg)
	    break;
	if (MessageCheckBodyIntegrity(msg)) {
	    DBQRemove(file, inbox, msg);
	    DBQFree(file, msg);
	} else {
	    i++;
	}
    }
}
