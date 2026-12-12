/*
 * soundblasterStream.c -- the DAC's stream (the C port of
 * soundblasterStream.asm): the stream's routine notifier for its
 * reading side, called with what is on it whenever the writer wrote.
 */
#include "soundblaster.h"

StreamToken streamSegment;
word dataOnStream;
/* (Port32) the stream whose reading side the notifier is: set before
 * the notifier, which DR_STREAM_SET_NOTIFY calls at once */
StreamToken notifyStream;

/*
 * SBDDACReadNotification: count bytes on the stream.  The blocks get as long as count, at most maxTransferSize (a tick's
 * worth); if the DAC had stopped (it ran out of data) it starts again.
 * The notification is acknowledged, so the next write tells again.
 * Port32: the stream is notifyStream (the asm had it in bx; a token
 * does not fit into the notifier's data word).
 */
void _pascal SBDDACReadNotification(word data, word count, word side)
{
    StreamData *sd;
    word len;

    (void) data;
    (void) side;
    ghal_crit_enter();
    if (count) {
	dataOnStream = count;
	len = maxTransferSize < count ? maxTransferSize : count;
	interruptTransferLength = len;
	if (!lastInterruptTransferLength) {
	    /* restartTransfer */
	    lastInterruptTransferLength = len;
	    SBDDACDMANextBlock(interruptTransferMode, len);
	    interruptTransferMode &= 0xfe;	/* no reference byte now */
	}
    }
    /* sendAck */
    if (notifyStream) {
	sd = StreamDataOf(notifyStream);
	sd->SD_reader.SSD_data.SN_ack = 0;
	sd->SD_state &= (byte) ~SS_RDATA;
    }
    ghal_crit_leave();
}
