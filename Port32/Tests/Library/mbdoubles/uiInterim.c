/*
 * uiInterim.c -- a test double: the way to the application object of the
 * library (MailboxApplicationClass, UI/uiApplication.goc) as nothing, for a
 * test of a layer below the UI layer.  (UI/uiNoApp.c is the real part.)
 */
#include "mailboxInt.h"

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
