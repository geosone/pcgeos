/*
 * uiNoApp.c -- what the library does with a message to its application
 * object when there is none (the library was loaded as a library only, the
 * application is not open): the references that the message would have
 * handed over are let go, nothing is shown.  Port32/ABI.md 13hd.
 */
#include "mailboxInt.h"

dword MailboxAppMessageNoApp(word message, dword cx, dword dx, dword bp,
			     word flags)
{
    (void) bp; (void) flags;
    switch (message) {
    case MAM_DISPLAY_OUTBOX_PANEL:
	MailboxFreeDisplayPanelBlocks(cx, dx, bp);
	break;
    case MAM_OUTBOX_CONFIRMATION:
    case MAM_OUTBOX_SENDABLE_CONFIRMATION:
	/* the reference that the Outbox added for the confirmation */
	DBQFree(MailboxGetAdminFile(), (cx << 16) | dx);
	break;
    case MAM_NOTIFY_UNSENDABLE:
	DBQFree(MailboxGetAdminFile(), (cx << 16) | dx);
	break;
    default:
	break;
    }
    return 0;
}

/* the outbox panel is not there: the blocks of its message are freed */
void MailboxFreeDisplayPanelBlocks(word type, dword b1, dword b2)
{
    if (b1)
	MemFree(b1);
    if (type == MDPT_BY_TRANSPORT && b2)
	MemFree(b2);
}
