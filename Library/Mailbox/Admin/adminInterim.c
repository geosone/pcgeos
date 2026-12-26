/*
 * adminInterim.c -- Port32: no Media, Inbox, Outbox yet.
 * What Admin starts in the layers above it, as an empty structure; each
 * goes when its layer is ported.
 */
#include "mailboxInt.h"



/* the init routines of the driver maps: Utils and Media will give them */

void AdminNewTransport(const char *name, dword token, DMapHandle map)
{
    (void) name;
    (void) token;
    (void) map;
}
