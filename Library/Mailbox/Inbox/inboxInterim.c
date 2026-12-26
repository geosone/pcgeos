/*
 * inboxInterim.c -- Port32: no Inbox in a test of a layer below it: what
 * the layers below call in it, as an empty structure.  The Inbox itself
 * (inboxInit.c, inboxRegister.c, ...) replaces it in the geode and in
 * test library.mailbox.inbox.
 */
#include "mailboxInt.h"

word InboxCreate(word *appTokens)
{
    *appTokens = 0;
    return MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
}

void InboxInit(void)
{
}

MailboxError InboxStoreAddresses(optr msg, const MailboxTransAddr *a, word num,
				 word option)
{
    word i;

    (void) option;
    for (i = 0; i < num; i++)
	if (MessageStoreAddress(msg, &a[i], 0))
	    return ME_NOT_ENOUGH_MEMORY;
    return ME_SUCCESS;
}

/* the message leaves the inbox (Inbox: also tells the application object) */
void MailboxAcknowledgeMessageReceipt(MailboxMessage msg)
{
    DBQRemove(MailboxGetAdminFile(), AdminGetInbox(), msg);
}

void InboxFix(void)
{
}
