/*
 * outboxInterim.c -- Port32: no Outbox in a test of a layer below it:
 * what the layers below call in it, as an empty structure (the addresses
 * are stored as they are: no medium, no duplicate detection; nothing is
 * told to anybody).  The Outbox itself (outboxInit.c, outboxRegister.c,
 * ...) replaces it in the geode and in the tests of the Message layer and
 * above.
 */
#include "mailboxInt.h"

word OutboxCreate(word *outboxMedia, word *outboxReasons)
{
    *outboxMedia = 0;
    *outboxReasons = 0;
    return MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
}

void OutboxInit(void)
{
}

MailboxError OutboxStoreAddresses(optr msg, const MailboxTransAddr *a, word num,
				  word option)
{
    word i;

    (void) option;
    for (i = 0; i < num; i++)
	if (MessageStoreAddress(msg, &a[i], 0))
	    return ME_NOT_ENOUGH_MEMORY;
    return ME_SUCCESS;
}

void OutboxCleanupAddresses(optr msg, optr addrArray)
{
    (void) msg; (void) addrArray;
}

void OutboxNotifyMediumAvailable(const MailboxMediumDesc *unit)
{
    (void) unit;
}

void OutboxNotifyMediumConnected(const MailboxMediumDesc *unit)
{
    (void) unit;
}

void OutboxNotifyMediumNotConnected(const MailboxMediumDesc *unit)
{
    (void) unit;
}

__attribute__((weak)) void OutboxThreadCancel(MainThreadData *d)
{
    (void) d;
}

void OutboxFix(void)
{
}

void OutboxMediaInitRefCounts(void)
{
}

void OutboxMediaAddRefForMsg(MailboxMessage msg)
{
    (void) msg;
}

void OutboxMediaDecRefCounts(void)
{
}
