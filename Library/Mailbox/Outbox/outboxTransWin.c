/*
 * outboxTransWin.c -- after the code of outboxTransWin.asm: the opening
 * and the end of the transmission window of an outbox message.
 * OutboxDoEvent is the callback of the application object's next-event
 * timer for each message of the outbox: a window that has closed, or one
 * that has opened with a medium that is there for an address, has the
 * user asked (the dialogs are the UI layer's) about each address that is
 * waiting; the others give the time the timer is to wake up at.
 * Port32/ABI.md 13go.  (The automatic retry after a temporary failure,
 * _AUTO_RETRY_AFTER_TEMP_FAILURE, is off in the asm and not ported.)
 */
#include "mailboxInt.h"

/* a medium for one of the addresses is there for it: TRUE stops */
static Boolean CheckAddress(MailboxInternalTransAddr *a, optr arr, optr msg,
			    void *data)
{
    MailboxMessageDesc *d = MessageDesc(msg);
    MailboxTransport t;

    (void) arr; (void) data;
    t.MT_id = d->MMD_transportId;
    t.MT_manuf = d->MMD_transportManuf;
    return OMCheckConnectable(a->MITA_medium, t, d->MMD_transOption,
			      MITA_OPAQUE(a), a->MITA_opaqueLen);
}

typedef struct {
    word	message;
    MailboxMessage msg;
} NotifyData;

/* one address: a waiting one, not on a list yet (and for a window that
 * opens, one that can be sent now) gets a list of its own (a talID with
 * the others of its medium) and the application object is told */
static Boolean EachAddr(MailboxInternalTransAddr *a, optr arr, optr msg,
			void *data)
{
    NotifyData *n = data;
    word talID;

    if (!(a->MITA_flags & MTF_STATE_MASK))	/* MAS_SENT */
	return FALSE;
    if (a->MITA_addrList)
	return FALSE;
    if (n->message == MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN) {
	MailboxMessageDesc *d = MessageDesc(msg);
	MailboxTransport t;

	t.MT_id = d->MMD_transportId;
	t.MT_manuf = d->MMD_transportManuf;
	if (!OMCheckConnectable(a->MITA_medium, t, d->MMD_transOption,
				MITA_OPAQUE(a), a->MITA_opaqueLen))
	    return FALSE;
    }
    talID = AdminAllocTALID();
    ORMarkAddresses(arr, a->MITA_medium, talID);
    DBQAddRef(MailboxGetAdminFile(), n->msg);
    MailboxAppMessage(n->message, n->msg >> 16, n->msg & 0xffff, talID,
		      MAPP_FORCE_QUEUE);
    return FALSE;
}

/* the user is told, per address; the boxes of the message that are open
 * go first */
static void NotifyUser(MailboxMessage msg, word message)
{
    NotifyData n;

    n.message = message;
    n.msg = msg;
    MailboxAppMessage(MAM_DISMISS_CONFIRM_BOXES, msg >> 16, msg & 0xffff, 0,
		      0);
    MessageAddrEnum(msg, EachAddr, &n);
}

Boolean OutboxDoEvent(VMFileHandle file, DBGroupAndItem item, void *data)
{
    MailboxEventData *e = data;
    optr ref;
    MailboxMessageDesc *d;
    dword t;
    Boolean notify;
    word which = 0;

    (void) file;
    d = MessageLock(item, &ref);
    if (!d)
	return FALSE;
    if (!(d->MMD_flags & MIMF_NOTIFIED_TRANS_WIN_CLOSE)) {
	t = d->MMD_transWinClose;
	if (!OutboxFileDateTimeAfter(t, e->MED_currentTime)) {
	    d->MMD_flags |= MIMF_NOTIFIED_TRANS_WIN_OPEN |
			    MIMF_NOTIFIED_TRANS_WIN_CLOSE;
	    which = MAM_OUTBOX_NOTIFY_TRANS_WIN_CLOSE;
	} else if (OutboxFileDateTimeAfter(e->MED_nextEventTime, t)) {
	    e->MED_nextEventTime = t;
	}
    }
    if (!which && !(d->MMD_flags & MIMF_NOTIFIED_TRANS_WIN_OPEN)) {
	t = d->MMD_transWinOpen;
	if (!OutboxFileDateTimeAfter(t, e->MED_currentTime)) {
	    notify = MessageAddrEnum(item, CheckAddress, NULL);
	    d = MessageDesc(ref);
	    if (notify) {
		d->MMD_flags |= MIMF_NOTIFIED_TRANS_WIN_OPEN;
		which = MAM_OUTBOX_NOTIFY_TRANS_WIN_OPEN;
	    }
	} else if (OutboxFileDateTimeAfter(e->MED_nextEventTime, t)) {
	    e->MED_nextEventTime = t;
	}
    }
    if (which)
	MessageDirty(ref);
    MessageUnlock(ref);
    if (which)
	NotifyUser(item, which);
    return FALSE;
}
