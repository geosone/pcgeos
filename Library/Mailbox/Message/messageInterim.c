/*
 * messageInterim.c -- Port32: no Inbox, Outbox, Main yet.  What the message
 * layer calls in them: the addresses are stored as they are (no medium,
 * no duplicate detection), nothing is told to the application object.
 * Each goes when its layer is ported.
 */
#include "mailboxInt.h"

static MailboxError StorePlain(optr msg, const MailboxTransAddr *a, word num)
{
    word i;

    for (i = 0; i < num; i++)
	if (MessageStoreAddress(msg, &a[i], 0))
	    return ME_NOT_ENOUGH_MEMORY;
    return ME_SUCCESS;
}

MailboxError InboxStoreAddresses(optr msg, const MailboxTransAddr *a, word num,
				 word option)
{
    (void) option;
    return StorePlain(msg, a, num);
}

MailboxError OutboxStoreAddresses(optr msg, const MailboxTransAddr *a,
				  word num, word option)
{
    (void) option;
    return StorePlain(msg, a, num);
}

void OutboxCleanupAddresses(optr addrArray)
{
    (void) addrArray;
}

void UtilForceQueueMailboxApp(word message, MailboxMessage msg)
{
    (void) message;
    (void) msg;
}

/* the message leaves the inbox (Inbox: also tells the application object) */
void MailboxAcknowledgeMessageReceipt(MailboxMessage msg)
{
    DBQRemove(MailboxGetAdminFile(), AdminGetInbox(), msg);
}
