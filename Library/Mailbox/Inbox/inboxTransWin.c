/*
 * inboxTransWin.c -- after the code of inboxTransWin.asm: the end of the
 * transmission window of an inbox message.  InboxDoEvent is the callback
 * of the application object's next-event timer for each message of the
 * inbox: when the window has closed and nobody was told, the message is
 * marked and the application object asks the user (the dialog is the
 * UI layer's; InboxTransWinCloseClass).  A window that is still open
 * gives the time the timer is to wake up at.  Port32/ABI.md 13go.
 */
#include "mailboxInt.h"

Boolean InboxDoEvent(VMFileHandle file, DBGroupAndItem item, void *data)
{
    MailboxEventData *e = data;
    optr ref;
    MailboxMessageDesc *d;
    dword close;

    (void) file;
    d = MessageLock(item, &ref);
    if (!d)
	return FALSE;
    if (d->MMD_flags & (MIMF_NOTIFIED_TRANS_WIN_CLOSE | MIMF_DELIVERED)) {
	MessageUnlock(ref);
	return FALSE;
    }
    close = d->MMD_transWinClose;
    if (OutboxFileDateTimeAfter(close, e->MED_currentTime)) {
	/* not yet: the earliest of these is the next event */
	if (OutboxFileDateTimeAfter(e->MED_nextEventTime, close))
	    e->MED_nextEventTime = close;
	MessageUnlock(ref);
	return FALSE;
    }
    d->MMD_flags |= MIMF_NOTIFIED | MIMF_NOTIFIED_TRANS_WIN_CLOSE;
    MessageDirty(ref);
    MessageUnlock(ref);
    DBQAddRef(MailboxGetAdminFile(), item);
    MailboxAppMessage(MAM_INBOX_NOTIFY_TRANS_WIN_CLOSE, item >> 16,
		      item & 0xffff, 0, 0);
    return FALSE;
}
