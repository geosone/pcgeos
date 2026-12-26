/*
 * adminInterim.c -- Port32: no Media, Inbox, Outbox yet.
 * What Admin starts in the layers above it, as an empty structure; each
 * goes when its layer is ported.
 */
#include "mailboxInt.h"

word MediaInit(word *mediaTrans, word media)
{
    (void) media;
    *mediaTrans = 0;
    return 0;
}


word InboxCreate(word *appTokens)
{
    *appTokens = 0;
    return MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
}

word OutboxCreate(word *outboxMedia, word *outboxReasons)
{
    *outboxMedia = 0;
    *outboxReasons = 0;
    return MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
}

void InboxInit(void)
{
}

void OutboxInit(void)
{
}

void AdminFixFile(void)
{
}

/* the init routines of the driver maps: Utils and Media will give them */

void AdminNewTransport(const char *name, dword token, DMapHandle map)
{
    (void) name;
    (void) token;
    (void) map;
}
