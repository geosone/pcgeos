/*
 * uiInterim.c -- Port32: no UI layer yet: the way to the application
 * object (MailboxApplicationClass, UI/uiApplication) as nothing; the
 * layer replaces it.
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

/* tests below the UI layer have no application object: the library geode
 * has the strong one (UI/uiApplication.goc) */
__attribute__((weak))
dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    return MailboxAppMessageNoApp(message, cx, dx, bp, flags);
}

/* the progress box of a thread (MailboxProgressBoxClass) */
__attribute__((weak))
void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

__attribute__((weak))
void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
}

/* the outbox panel is not there: the blocks of its message are freed */
void MailboxFreeDisplayPanelBlocks(word type, dword b1, dword b2)
{
    if (b1)
	MemFree(b1);
    if (type == MDPT_BY_TRANSPORT && b2)
	MemFree(b2);
}

