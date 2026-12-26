/*
 * adminInterim.c -- Port32: no Media layer yet in a test of a layer below
 * it.  The init routine of the transport driver map is the media layer's
 * (Media/mediaTransport.c: MediaNewTransport; Media/mediaInterim.c has an
 * empty one for the tests below it).
 */
#include "mailboxInt.h"

void AdminNewTransport(const char *name, dword token, DMapHandle map)
{
    MediaNewTransport(name, token, map);
}
