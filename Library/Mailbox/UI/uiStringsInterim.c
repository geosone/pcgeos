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
    }
    return "";
}
