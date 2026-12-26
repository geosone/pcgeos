/*
 * uiStrings.c -- after uiStrings.asm: the library's strings.  Port32: the
 * English texts until the strings are localized with the UI layer
 * (the localization tables of the 16-bit build).
 */
#include "mailboxInt.h"

const char *MailboxLocalString(MailboxString id)
{
    switch (id) {
    case MBS_SENT_UPON_REQUEST:
	return "Message will be sent upon request";
    case MBS_MEDIUM_NOT_AVAILABLE:
	return "Transmission medium not available";
    case MBS_MEDIUM_BUSY:
	return "Transmission medium in use";
    case MBS_NOT_TIME_FOR_TRANSMISSION:
	return "Transmit time not reached";
    }
    return "";
}
