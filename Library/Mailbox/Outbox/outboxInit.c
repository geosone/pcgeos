/*
 * outboxInit.c -- after outboxInit.asm: the outbox's queue, media block
 * and reasons made with a new admin file, the repair after a crash.
 * Port32/ABI.md 13gi.
 */
#include "mailboxInt.h"

#define MBDBQR_OUTBOX_ADD	3

/*
 * OutboxCreate: the outbox queue (its add routine is OutboxMessageAdded),
 * the media block (two element arrays: the pairs of medium and transport,
 * the units) and the reasons (a name array); the blocks go to the caller.
 */
word OutboxCreate(word *outboxMedia, word *outboxReasons)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle queue, media, reasons;
    MemHandle mh;
    ChunkHandle ch;

    DBQRegisterRoutine(MBDBQR_OUTBOX_ADD, (void *) OutboxMessageAdded);
    queue = MessageCreateQueue(MBDBQR_OUTBOX_ADD);
    media = VMAllocLMem(file, LMEM_TYPE_GENERAL, sizeof(LMemBlockHeader));
    {
	LMemBlockHeader *h = VMLock(file, media, &mh);

	ch = ElementArrayCreate(mh, sizeof(OutboxMTPair), 0, 0);
	EC_ERROR_IF(ch != h->LMBH_offset,
		    OUTBOX_MEDIUM_TRANSPORT_MAP_NOT_FIRST_CHUNK);
	/* the units have different sizes */
	ch = ElementArrayCreate(mh, 0, 0, 0);
	EC_ERROR_IF(ch != ((LMemBlockHeader *) MemDeref(mh))->LMBH_offset + 2,
		    OUTBOX_MEDIUM_UNIT_ARRAY_NOT_SECOND_CHUNK);
	VMDirty(mh);
	VMUnlock(mh);
    }
    VMModifyUserID(file, media, MBVMID_OUTBOX_MEDIA);
    reasons = VMAllocLMem(file, LMEM_TYPE_GENERAL, sizeof(LMemBlockHeader));
    {
	LMemBlockHeader *h = VMLock(file, reasons, &mh);

	ch = NameArrayCreate(mh, 0, 0, 0);
	EC_ERROR_IF(ch != h->LMBH_offset, OUTBOX_REASON_MAP_NOT_FIRST_CHUNK);
	VMDirty(mh);
	VMUnlock(mh);
    }
    VMModifyUserID(file, reasons, MBVMID_OUTBOX_REASONS);
    *outboxMedia = media;
    *outboxReasons = reasons;
    return queue;
}

/* every session: the add routine of the outbox */
void OutboxInit(void)
{
    DBQRegisterRoutine(MBDBQR_OUTBOX_ADD, (void *) OutboxMessageAdded);
}

/* an address that was being sent is just there again; TRUE if there is
 * one that is not sent */
static Boolean FixCallback(MailboxInternalTransAddr *a, optr arr, optr msg,
			   void *data)
{
    (void) arr;
    a->MITA_addrList = 0;
    if (MTF_STATE(a) != MAS_SENT) {
	MTF_SET_STATE(a, MAS_EXISTS);
	*(Boolean *) data = TRUE;
    }
    MessageDirty(msg);
    return FALSE;
}

/*
 * OutboxFix: the arrays of the admin file repaired; the messages in the
 * outbox: no address is being transmitted, a message with nothing left to
 * send or a damaged body goes.
 */
void OutboxFix(void)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle outbox = AdminGetOutbox();
    dword index = 0;

    UtilFixTwoChunkArraysInBlock(file, AdminGetOutboxMedia());
    UtilFixOneChunkArrayInBlock(file, AdminGetReasons());
    for (;;) {
	DBGroupAndItem item = DBQGetItemNoRef(file, outbox, index);
	Boolean unsent = FALSE;

	if (!item)
	    break;
	MessageAddrEnum(item, FixCallback, &unsent);
	if (!unsent || MessageCheckBodyIntegrity(item)) {
	    DBQRemove(file, outbox, item);
	    DBQFree(file, item);
	    continue;
	}
	index++;
    }
}
