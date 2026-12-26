/*
 * mediaInterim.c -- Port32: no transport map in a test of a layer below it
 * (Media/mediaTransport.c): nothing is known of the transports of a medium,
 * and an address is significant as a whole.
 */
#include "mailboxInt.h"

void MediaTransportNewMedium(MediumType medium)
{
    (void) medium;
}

void MediaEnsureTransportInfo(MailboxTransport transport, word transOption,
			     MediumType medium)
{
    (void) transport; (void) transOption; (void) medium;
}

word MediaGetTransportSigAddrBytes(MediumType medium, MailboxTransport transport,
				  word transOption)
{
    (void) medium; (void) transport; (void) transOption;
    return 0xffff;
}

word MediaGetTransports(MediumType medium, MailboxTransport *list,
		       word *options, word max)
{
    (void) medium; (void) list; (void) options; (void) max;
    return 0;
}

void MediaNewTransport(const char *name, dword token, DMapHandle map)
{
    (void) name; (void) token; (void) map;
}
