/*
 * utilsC.c -- after utilsC.asm: the C entry points of the driver loading
 * (mailbox.goh).  The asm stubs took the storage or transport on the stack
 * and put it into cx:dx; here the token is made of its two words.  A driver
 * that cannot be loaded gives 0 and its error in *error.
 */
#include "mailboxInt.h"

GeodeHandle MailboxLoadTransportDriver(MailboxTransport transport,
				       GeodeLoadError *error)
{
    GeodeHandle gh;

    if (MailboxLoadTransportDriverByToken(
	    MailboxMakeToken((word) transport.MT_id, transport.MT_manuf),
	    error, &gh))
	return 0;
    return gh;
}

GeodeHandle MailboxLoadDataDriver(MailboxStorage storage,
				  GeodeLoadError *error)
{
    GeodeHandle gh;

    if (MailboxLoadDataDriverByToken(
	    MailboxMakeToken(storage.MS_id, storage.MS_manuf), error, &gh))
	return 0;
    return gh;
}

/* the asm's MailboxLoadDataDriverWithError is MailboxLoadDataDriver */
GeodeHandle MailboxLoadDataDriverWithError(MailboxStorage storage,
					   GeodeLoadError *error)
{
    return MailboxLoadDataDriver(storage, error);
}
