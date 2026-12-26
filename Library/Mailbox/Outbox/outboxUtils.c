/*
 * outboxUtils.c -- after outboxUtils.asm: what the outbox's parts share.
 * OUDeleteMessage (the details dialog: the UI layer) is not here.
 */
#include <string.h>
#include "mailboxInt.h"

/* OUCompareAddresses: the significant bytes of the addresses (the shorter
 * of both, at most sigBytes) are the same */
Boolean OUCompareAddresses(const MailboxInternalTransAddr *a,
			   const MailboxInternalTransAddr *b, word sigBytes)
{
    word n = a->MITA_opaqueLen;

    EC_ERROR_IF(a->MITA_medium != b->MITA_medium,
		ADDRESSES_USE_DIFFERENT_MEDIUM);
    if (b->MITA_opaqueLen < n)
	n = b->MITA_opaqueLen;
    if (sigBytes < n)
	n = sigBytes;
    return !n || !memcmp(MITA_OPAQUE(a), MITA_OPAQUE(b), n);
}

typedef struct {
    word	talID;
    word	index;
    word	count;
    Boolean	found;
} NextData;

static Boolean NextCallback(void *element, void *data)
{
    NextData *n = data;

    if (((MailboxInternalTransAddr *) element)->MITA_addrList == n->talID) {
	n->index = n->count;
	n->found = TRUE;
	return TRUE;
    }
    n->count++;
    return FALSE;
}

/*
 * OUFindNextAddr: the first address of the message from `start' on that
 * is marked with the TalID (an address index with TID_ADDR_INDEX: that
 * address if it is not sent); *found is its number.
 */
Boolean OUFindNextAddr(MailboxMessage msg, word talID, word start, word *found)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    optr arr;
    Boolean yes = FALSE;

    if (!d)
	return FALSE;
    arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);
    if (talID & TID_ADDR_INDEX) {
	word n = talID & TID_NUMBER;
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, n, NULL);

	if (a && MTF_STATE(a) != MAS_SENT) {
	    *found = n;
	    yes = TRUE;
	}
    } else {
	NextData n;

	n.talID = talID;
	n.index = 0;
	n.count = start;
	n.found = FALSE;
	ChunkArrayEnumRange(arr, start, 0xffff, &n, NextCallback);
	if (n.found) {
	    *found = n.index;
	    yes = TRUE;
	}
    }
    MessageUnlock(ref);
    return yes;
}

/* OUUnmarkAddresses: the addresses of the first one marked with the TalID
 * and its medium no longer are */
void OUUnmarkAddresses(MailboxMessage msg, word talID)
{
    optr ref;
    MailboxMessageDesc *d;
    word first, medium, i, count;
    optr arr;

    if (!OUFindNextAddr(msg, talID, 0, &first)) {
	EC_ERROR(NO_MESSAGE_ADDRESS_MARKED_WITH_GIVEN_ID);
	return;
    }
    d = MessageLock(msg, &ref);
    arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);
    medium = ((MailboxInternalTransAddr *) ChunkArrayElementToPtr(arr, first, NULL))
		->MITA_medium;
    count = ChunkArrayGetCount(arr);
    for (i = 0; i < count; i++) {
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, i, NULL);

	if (a->MITA_medium == medium)
	    a->MITA_addrList = 0;
    }
    MessageDirty(ref);
    MessageUnlock(ref);
}

static Boolean UnsentCallback(MailboxInternalTransAddr *a, optr arr, optr msg,
			      void *data)
{
    (void) arr; (void) msg; (void) data;
    return MTF_STATE(a) != MAS_SENT;
}

/*
 * OUDeleteMessageIfNothingUnsent: when every address is sent the message
 * leaves the outbox and is freed (the application object is told);
 * TRUE if it did.
 */
Boolean OUDeleteMessageIfNothingUnsent(MailboxMessage msg)
{
    VMFileHandle file = MailboxGetAdminFile();

    if (MessageAddrEnum(msg, UnsentCallback, NULL))
	return FALSE;
    if (!DBQRemove(file, AdminGetOutbox(), msg))
	return FALSE;
    DBQFree(file, msg);
    UtilUpdateAdminFile();
    MailboxAppMessage(MAM_BOX_CHANGED, msg >> 16, msg & 0xffff,
		      MABC_MAKE(MACT_REMOVED, TRUE, MABC_ALL), 0);
    return TRUE;
}
