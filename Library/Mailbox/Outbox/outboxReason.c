/*
 * outboxReason.c -- after outboxReason.asm: why a message waits.  The
 * reasons are texts in a name array of the admin file (reference counted:
 * every address with a reason holds one); an address has the element
 * number in MITA_reason.
 */
#include <string.h>
#include "mailboxInt.h"

static optr ORLock(MemHandle *mh)
{
    VMFileHandle file = MailboxGetAdminFile();
    word block = AdminGetReasons();
    LMemBlockHeader *h;
#if ERROR_CHECK
    VMInfoStruct info;

    EC_ERROR_IF(!VMInfo(file, block, &info) ||
		info.userId != MBVMID_OUTBOX_REASONS, OUTBOX_REASON_MAP_INVALID);
#endif
    h = VMLock(file, block, mh);
    return ConstructOptr(*mh, h->LMBH_offset);
}

/* ORStoreReason: the text has an element (a reference more if it had one);
 * its number */
word ORStoreReason(const char *text)
{
    MemHandle mh;
    optr arr = ORLock(&mh);
    word token = NameArrayAdd(arr, text, 0, 0, NULL);

    VMDirty(mh);
    VMUnlock(mh);
    return token;
}

/* OutboxGetReason: the text of the reason (MBAlloc'ed; MBFree it) */
char *OutboxGetReason(word token)
{
    MemHandle mh;
    optr arr = ORLock(&mh);
    word size;
    NameArrayElement *e = ChunkArrayElementToPtr(arr, token, &size);
    word len;
    char *text;

    EC_ERROR_IF(!e || e->NAE_meta.REH_refCount.WAAH_high == EA_FREE_ELEMENT,
		OUTBOX_INVALID_REASON_TOKEN);
    len = size - (word) sizeof(NameArrayElement);
    text = MBAlloc(len + 1);
    memcpy(text, (byte *) e + sizeof(NameArrayElement), len);
    text[len] = '\0';
    VMUnlock(mh);
    return text;
}
