/*
 * mainInterim.c -- Port32: no Inbox, Outbox, UI yet.  What Main tells
 * them; each goes when its layer is ported.
 */
#include "mailboxInt.h"

void InboxNotifyAppLoaded(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void InboxNotifyAppNotLoaded(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void InboxNotifyNewForegroundApp(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void InboxNotifyNewIACPBinding(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void InboxNotifyRemoveIACPBinding(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void OutboxThreadCancel(MainThreadData *d)
{
    (void) d;
}

void MainProgressBoxRemove(optr progress)
{
    (void) progress;
}

void MainTellApp(Boolean haveClients)
{
    (void) haveClients;
}
