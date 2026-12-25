/*
 * adminInterim.c -- Port32: no VMStore, Media, Inbox, Outbox, DBQ yet.
 * What Admin starts in the layers above it, as an empty structure; each
 * goes when its layer is ported (VMStore first).
 */
#include "mailboxInt.h"

word MediaInit(word *mediaTrans, word media)
{
    (void) media;
    *mediaTrans = 0;
    return 0;
}

word VMStoreInit(word vmStore)
{
    return vmStore;
}

word InboxCreate(word *appTokens)
{
    *appTokens = 0;
    return 0;
}

word OutboxCreate(word *outboxMedia, word *outboxReasons)
{
    *outboxMedia = 0;
    *outboxReasons = 0;
    return 0;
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
void AdminNewDataDriver(const char *name, dword token, DMapHandle map)
{
    (void) name;
    (void) token;
    (void) map;
}

void AdminNewTransport(const char *name, dword token, DMapHandle map)
{
    (void) name;
    (void) token;
    (void) map;
}
