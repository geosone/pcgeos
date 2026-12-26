/*
 * mainInterim.c -- Port32: no Inbox, Outbox, UI yet.  What Main tells
 * them; each goes when its layer is ported.
 */
#include "mailboxInt.h"

void OutboxThreadCancel(MainThreadData *d)
{
    (void) d;
}

void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}
