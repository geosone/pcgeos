/*
 * mediaInterim.c -- Port32: no Outbox, Main, transport map yet.  What the
 * status layer tells them; each goes when its layer is ported.
 */
#include "mailboxInt.h"

void MediaTransportNewMedium(MediumType medium)
{
    (void) medium;
}

/* the transport map (Media/mediaTransport.asm): nothing is known of the
 * transports of a medium, and an address is significant as a whole */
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
