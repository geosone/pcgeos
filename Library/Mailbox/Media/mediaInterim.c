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

void UtilSendToMailboxApp(word message)
{
    (void) message;
}
