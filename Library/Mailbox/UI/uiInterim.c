/*
 * uiInterim.c -- Port32: no UI layer yet: the way to the application
 * object (MailboxApplicationClass, UI/uiApplication) as nothing; the
 * layer replaces it.
 */
#include "mailboxInt.h"

dword MailboxAppMessage(word message, dword cx, dword dx, dword bp, word flags)
{
    (void) message; (void) cx; (void) dx; (void) bp; (void) flags;
    return 0;
}

/* the progress box of a thread (MailboxProgressBoxClass) */
void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

void MainProgressBoxSetup(optr box, ThreadHandle thread, word gen)
{
    (void) box; (void) thread; (void) gen;
}
