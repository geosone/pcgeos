/*
 * mainNotify.c -- after mainNotify.asm: the notifications of the system
 * that the mailbox hooks (SST_MAILBOX: an application loaded or not, the
 * foreground application, IACP bindings; SST_MEDIUM: a medium available,
 * not, connected, not).  They come on any thread, so the hook only
 * queues the parameters to the mailbox process (MainQueueNotify,
 * mainProcess.goc); its method (MSG_MP_MAILBOX_NOTIFY,
 * MSG_MP_MEDIUM_NOTIFY) calls the Dispatch routine here, which calls the
 * routine of the notification.  A medium notification with a memory block
 * for the unit (SNF_WORD2_MEM) frees the block when it is done.
 * Port32/ABI.md 13gf.
 */
#include "mailboxInt.h"

typedef void MailboxNotifyRoutine(dword ax, dword bx, dword cx, dword dx);

static MailboxNotifyRoutine *const mailboxRoutines[] = {
    InboxNotifyAppLoaded,		/* MSN_APP_LOADED */
    InboxNotifyAppNotLoaded,		/* MSN_APP_NOT_LOADED */
    InboxNotifyNewForegroundApp,	/* MSN_NEW_FOCUS_APP */
    InboxNotifyNewIACPBinding,		/* MSN_NEW_IACP_BINDING */
    InboxNotifyRemoveIACPBinding	/* MSN_REMOVE_IACP_BINDING */
};

static void (*const mediumRoutines[])(MediumType, dword, MediumUnitType) = {
    MediaNotifyMediumAvailable,		/* MESN_MEDIUM_AVAILABLE */
    MediaNotifyMediumNotAvailable,	/* MESN_MEDIUM_NOT_AVAILABLE */
    MediaNotifyMediumConnected,		/* MESN_MEDIUM_CONNECTED */
    MediaNotifyMediumNotConnected	/* MESN_MEDIUM_NOT_CONNECTED */
};

/* MainMailboxNotify: the hook of SST_MAILBOX; the words are the asm's
 * ax, bx, cx, dx of the notification (word1 to word4 of the send) */
void MainMailboxNotify(SysSubsystemType subsys, SysNotificationType notif,
		       dword w1, dword w2, dword w3, dword w4)
{
    MailboxNotifyParams p;

    (void) subsys;
    p.MBNP_notification = notif & SNF_NOTIFICATION;
    EC_ERROR_IF(p.MBNP_notification >= sizeof(mailboxRoutines) /
		sizeof(mailboxRoutines[0]), UNKNOWN_MAILBOX_NOTIFICATION);
    p.MBNP_ax = w1;
    p.MBNP_bx = w2;
    p.MBNP_cx = w3;
    p.MBNP_dx = w4;
    MainQueueNotify(FALSE, &p, sizeof(p));
}

/* MainMediumNotify: the hook of SST_MEDIUM; word1 the unit type, word2 the unit,
 * word3, word4 the medium (the manufacturer, the id) */
void MainMediumNotify(SysSubsystemType subsys, SysNotificationType notif,
		      dword w1, dword w2, dword w3, dword w4)
{
    MediumNotifyParams p;

    (void) subsys;
    p.MNP_notification = notif;
    EC_ERROR_IF((notif & SNF_NOTIFICATION) >= sizeof(mediumRoutines) /
		sizeof(mediumRoutines[0]), UNKNOWN_MEDIUM_NOTIFICATION);
    p.MNP_unitType = (byte) w1;
    p.MNP_unit = w2;
    p.MNP_medium.MET_manuf = (ManufacturerID) w3;
    p.MNP_medium.MET_id = (word) w4;
    MainQueueNotify(TRUE, &p, sizeof(p));
}

void MainMailboxNotifyDispatch(const MailboxNotifyParams *p)
{
    mailboxRoutines[p->MBNP_notification](p->MBNP_ax, p->MBNP_bx,
					  p->MBNP_cx, p->MBNP_dx);
}

void MainMediumNotifyDispatch(const MediumNotifyParams *p)
{
    mediumRoutines[p->MNP_notification & SNF_NOTIFICATION](
	p->MNP_medium, p->MNP_unit, (MediumUnitType) p->MNP_unitType);
    if (p->MNP_notification & SNF_WORD2_MEM)
	MemFree((MemHandle) p->MNP_unit);
}
