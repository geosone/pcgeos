/*
 * mediaInterim.c -- Port32: no Outbox, Main, transport map yet.  What the
 * status layer tells them; each goes when its layer is ported.
 */
#include "mailboxInt.h"

void MediaTransportNewMedium(MediumType medium)
{
    (void) medium;
}

void OutboxNotifyMediumAvailable(MediumType medium)
{
    (void) medium;
}

void OutboxNotifyMediumNotAvailable(MediumType medium)
{
    (void) medium;
}

void OutboxNotifyMediumConnected(MediumType medium)
{
    (void) medium;
}

void OutboxNotifyMediumNotConnected(MediumType medium)
{
    (void) medium;
}

/* MailboxAppMessage: the one way to the application object MailboxApp
 * (MailboxApplicationClass, UI layer; Port32: no UI yet): nothing is sent */
dword MailboxAppMessage(word message, dword cx, dword dx, dword bp,
			word flags)
{
    (void) message; (void) cx; (void) dx; (void) bp; (void) flags;
    return 0;
}
