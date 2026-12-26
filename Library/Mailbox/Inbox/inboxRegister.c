/*
 * inboxRegister.c -- after inboxRegister.asm: a message is added to the
 * inbox (the DBQ's add routine), delivered, acknowledged, retargeted.
 *
 * InboxMessageAdded: starts the timer for the next event if the message
 * has a transmission window, gives the message's application its element
 * in the token array (one reference more), tells the UI that the message
 * exists, and, by priority: emergency messages and those for an
 * application that is not queried while in the foreground and is it now
 * go to the application at once (MSG_MP_SEND_MESSAGE_AVAILABLE_
 * NOTIFICATION to the process, mainProcess.goc; the message gets a
 * reference for that); first class messages are counted and also
 * delivered; third class ones wait.  An urgent one (priority 1) opens the
 * application's inbox panel.
 *
 * The delivery to the application itself (IACP) is in the process class's
 * method: Inbox/inboxRegister.goc.  Port32/ABI.md 13gh.
 */
#include <string.h>
#include "mailboxInt.h"

void IRSendRebuild(void)
{
    MailboxAppMessage(MAM_REBUILD_INBOX_APP_LIST, 0, 0, 0, MAPP_FORCE_QUEUE);
}

/* IRNotifyDestApp: queue "message available" for the message's application
 * to the process (the message gets a reference the notification drops) */
void IRNotifyDestApp(MailboxMessage msg)
{
    SendMsgAvailableNotifParams p;

    DBQAddRef(MailboxGetAdminFile(), msg);
    memset(&p, 0, sizeof(p));
    MailboxGetDestApp(msg, &p.SMANP_destApp);
    p.SMANP_message = msg;
    p.SMANP_ifLoaded = FALSE;
    MainQueueSendAvailable(&p);
}

static void DoPrioritySpecific(MailboxMessage msg, const GeodeToken *app,
			       byte appFlags, word msgFlags)
{
    word priority = msgFlags & MMF_PRIORITY;
    word first = MMP_FIRST_CLASS << MMF_PRIORITY_OFFSET;
    Boolean notify = FALSE;

    if ((appFlags & IAF_DONT_QUERY_IF_FOREGROUND) &&
	!memcmp(&inboxFocusApp, app, sizeof(GeodeToken))) {
	notify = TRUE;			/* it is in the foreground */
    } else if (priority == 0) {
	notify = TRUE;			/* emergency */
    } else if (priority == first) {
	inboxNumFirstClassMessages++;	/* counted, not told */
	return;
    } else if (priority < first) {
	dword chars;			/* urgent: its panel opens */

	memcpy(&chars, app->GT_chars, 4);
	MailboxAppMessage(MAM_DISPLAY_INBOX_PANEL, chars, app->GT_manufID, 0, 0);
	return;
    } else {
	return;				/* third class waits */
    }
    IRNotifyDestApp(msg);
    if (priority == first)
	inboxNumFirstClassMessages++;
}

/*
 * InboxMessageAdded: the add routine of the inbox queue (DBQ routine
 * number MBDBQR_INBOX_ADD), the message is in the queue.
 */
void InboxMessageAdded(VMFileHandle file, VMBlockHandle queue,
		       DBGroupAndItem item)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(item, &ref);
    GeodeToken app;
    word msgFlags = d->MMD_flags, element;
    dword winClose = d->MMD_transWinClose;
    byte appFlags;
    Boolean newOne;
    word refs;

    (void) file;
    (void) queue;
    memcpy(&app.GT_chars, d->MMD_destAppChars, 4);
    app.GT_manufID = d->MMD_destAppManuf;
    MessageUnlock(ref);
    if (winClose != 0xffffffff)
	MailboxAppMessage(MAM_START_NEXT_EVENT_TIMER, winClose, 0, 0, 0);
    refs = IATAddReference(&app, &appFlags, &element, &newOne);
    /* an alias that is known: the message is for the real application */
    if (!newOne && (appFlags & IAF_IS_ALIAS)) {
	GeodeToken real;

	if (IATResolveAlias(element, &real)) {
	    IATReleaseReference(element);
	    app = real;
	    refs = IATAddReference(&app, &appFlags, &element, &newOne);
	    ref = 0;
	    d = MessageLock(item, &ref);
	    memcpy(d->MMD_destAppChars, &app.GT_chars, 4);
	    d->MMD_destAppManuf = app.GT_manufID;
	    MessageDirty(ref);
	    MessageUnlock(ref);
	}
    }
    if (newOne || refs == 2)
	IRSendRebuild();
    MailboxAppMessage(MAM_BOX_CHANGED, item >> 16, item & 0xffff,
		      MABC_MAKE(MACT_EXISTS, FALSE, MABC_ALL), MAPP_FORCE_QUEUE);
    DoPrioritySpecific(item, &app, appFlags, msgFlags);
}

/* IRMessageRemoved: the message leaves the inbox: its application has one
 * reference less (and the list is built again if it had no other) */
void IRMessageRemoved(MailboxMessage msg)
{
    optr ref;
    MailboxMessageDesc *d;
    GeodeToken app;
    word element;

    MailboxAppMessage(MAM_BOX_CHANGED, msg >> 16, msg & 0xffff,
		      MABC_MAKE(MACT_REMOVED, FALSE, MABC_ALL),
		      MAPP_FORCE_QUEUE);
    d = MessageLock(msg, &ref);
    memcpy(&app.GT_chars, d->MMD_destAppChars, 4);
    app.GT_manufID = d->MMD_destAppManuf;
    MessageUnlock(ref);
    if (IATFindTokenInArray(&app, &element)) {
	if (IATReleaseReference(element))
	    IRSendRebuild();
    }
}

/* MailboxAcknowledgeMessageReceipt: the application has the message */
void MailboxAcknowledgeMessageReceipt(MailboxMessage msg)
{
    optr ref;
    MailboxMessageDesc *d;

    if (!DBQRemove(MailboxGetAdminFile(), AdminGetInbox(), msg))
	return;			/* it was not in the inbox */
    d = MessageLock(msg, &ref);
    d->MMD_flags |= MIMF_DELIVERED;
    MessageDirty(ref);
    MessageUnlock(ref);
    IRMessageRemoved(msg);
    UtilUpdateAdminFile();
}

/* InboxRetargetMessage: the message is for another application now */
void InboxRetargetMessage(MailboxMessage msg, const GeodeToken *app)
{
    optr ref;
    MailboxMessageDesc *d;

    IRMessageRemoved(msg);
    d = MessageLock(msg, &ref);
    d->MMD_flags &= ~MIMF_APPLICATION_NOTIFIED;
    memcpy(d->MMD_destAppChars, &app->GT_chars, 4);
    d->MMD_destAppManuf = app->GT_manufID;
    MessageDirty(ref);
    MessageUnlock(ref);
    InboxMessageAdded(MailboxGetAdminFile(), AdminGetInbox(), msg);
}

/*
 * The method MSG_MP_SEND_MESSAGE_AVAILABLE_NOTIFICATION of the Inbox
 * (the message's application is told that it has a message, through IACP)
 * is in Main/mainProcess.goc with the process class: goc has one file for
 * the class.
 */

/* InboxStoreAddresses: the addresses of a message to the inbox, as they
 * are (no medium: the inbox has no duplicate detection) */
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
