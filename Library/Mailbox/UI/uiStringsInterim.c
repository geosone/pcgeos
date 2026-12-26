/*
 * uiStringsInterim.c -- Port32: the strings of Library/Mailbox/UI/uiStrings.goc
 * as plain English text, for the tests of the layers below the UI layer
 * (which are built without the goc object of the resource).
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
    case MBS_CANNOT_LOAD_DRIVER:
	return "Transport driver cannot be loaded";
    case MBS_COULDNT_PREPARE:
	return "Message could not be prepared for sending";
    case MBS_MESSAGE_UNSENDABLE:
	return "Message cannot be sent";
    case MBS_NOT_ENOUGH_DISK_SPACE:
	return "Not enough disk space to prepare the message";
    case MBS_USER_CANCELED:
	return "Canceled by the user";
    case MBS_CONNECTING:
	return "Connecting...";
    case MBS_PREPARING:
	return "Preparing:";
    case MBS_LOST_CONNECTION:
	return "Lost Connection To...";
    case MBS_TO_DESTINATION:
	return "To: ";
    case MBS_TRANSPORT_SEPARATOR:
	return ": ";
    case MBS_NOW:
	return "Now";
    case MBS_ETERNITY:
	return "Eternity";
    case MBS_RETRY:
	return "Retry";
    case MBS_SEND_AT:
	return "At";
    case MBS_UPON_REQUEST:
	return "Upon request";
    case MBS_WAITING:
	return "Waiting";
    case MBS_SHORT_DATE_SEPARATOR:
	return " ";
    case MBS_LONG_DATE_SEPARATOR:
	return " at ";
    case MBS_UNKNOWN_APP:
	return "Unknown Application";
    case MBS_PAGE_N:
	return "Page \1";
    case MBS_PAGE_N_OF_M:
	return "Page \1 of \2";
    case MBS_ONE_BYTE:
	return "1 byte";
    case MBS_BYTES:
	return "\1 bytes";
    case MBS_PROGRESS_TITLE:
	return "\1 Progress";
    case MBS_UNSENDABLE_TEXT:
	return "This message cannot be sent: \1 If this condition isn't temporary, you may wish to delete the message.";
    case MBS_VERB_ACTIVE + 0: return "Deliver";
    case MBS_VERB_ACTIVE + 1: return "View";
    case MBS_VERB_ACTIVE + 2: return "Play";
    case MBS_VERB_ACTIVE + 3: return "Accept";
    case MBS_VERB_ACTIVE + 4: return "Read";
    case MBS_VERB_ACTIVE + 5: return "File";
    case MBS_VERB_PASSIVE + 0: return "delivered";
    case MBS_VERB_PASSIVE + 1: return "viewed";
    case MBS_VERB_PASSIVE + 2: return "played";
    case MBS_VERB_PASSIVE + 3: return "accepted";
    case MBS_VERB_PASSIVE + 4: return "read";
    case MBS_VERB_PASSIVE + 5: return "filed";
    case MBS_SOMEONE_ELSE: return "Someone Else";
    case MBS_PRIORITY + 0: return "Emergency";
    case MBS_PRIORITY + 1: return "Urgent";
    case MBS_PRIORITY + 2: return "First class";
    case MBS_PRIORITY + 3: return "Third class";
    case MBS_UNAVAILABLE: return "Unavailable";
    case MBS_MESSAGE_INVALID: return "Message is invalid";
    case MBS_NO_FORMAT_ACCEPTABLE:
	return "This application cannot create a message that is acceptable to the transport means you selected.";
    case MBS_CANNOT_LOAD_TRANSPORT: return "Unable to load the transporter you selected.";
    }
    return "";
}
