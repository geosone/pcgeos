/*
 * bsstream.c -- the DAC's stream (the C port of bsstream.asm): the
 * stream's routine notifier for its reading side, called with what is on
 * it whenever the writer wrote, and BSDischargeStream, which moves it
 * into the secondary buffer (bswav.c) and gives the room back to the
 * writer.
 *
 * Port32: nothing here waits.  The asm's notification waited a tick at a
 * time (60 at most) for the interrupt to play a half of the buffer, in
 * the writer's thread; the sound library's writer notifier (which runs
 * the notification again from inside its own, with interrupts off) would
 * never see it come back.  Now the notification takes what the buffer has
 * room for and leaves the rest on the stream; the interrupt, which frees
 * a half, goes on from there (BSPumpStream), and a timer starts the DSP
 * when the buffer has not filled up for a while (the end of a sample).
 * The stream is notifyStream (the asm had it in bx; a token does not
 * fit into the notifier's data word).
 */
#include "bsd8st.h"
#include <timer.h>

StreamToken notifyStream;

/* how long a partly filled buffer waits for more before the DSP plays
 * it (ticks) */
#define BS_START_TIMEOUT	20

static word writeGeneration;

/*
 * BSDischargeStream: at most count bytes of the stream into the free
 * part of the secondary buffer, the reader's pointer moved on and the
 * room given back to the writer (who is told); returns the bytes taken.
 */
word BSDischargeStream(word count)
{
    StreamData *sd;
    word n, si, ptr;

    if (!streamSegment || !count)
	return 0;
    ghal_crit_enter();
    sd = StreamDataOf(streamSegment);
    si = sd->SD_reader.SSD_ptr;
    if (!secBuf.ptr)
	n = count;			/* nobody to play it: gone */
    else if (!bufferFree)
	n = 0;
    else
	n = BSSecondWrite(sd, &si, count);
    if (n) {
	sd->SD_reader.SSD_sem.Sem_value =
	    (sword) (sd->SD_reader.SSD_sem.Sem_value - (sword) n);
	KSemAdd(&sd->SD_writer.SSD_sem, (sword) n);
	ptr = (word) (n + sd->SD_reader.SSD_ptr);
	if (ptr >= sd->SD_max)
	    ptr = (word) (ptr - sd->SD_max + SD_DATA_OFFSET);	/* modulos */
	sd->SD_reader.SSD_ptr = ptr;
	StreamWriteDataNotify(sd);
    }
    ghal_crit_leave();
    return n;
}

/* BSPumpStream: what is on the stream into the buffer, as far as it has
 * room (the notification, and the interrupt for a half played) */
void BSPumpStream(void)
{
    StreamData *sd;
    sword v;

    if (!streamSegment)
	return;
    sd = StreamDataOf(streamSegment);
    for (;;) {
	v = sd->SD_reader.SSD_sem.Sem_value;
	if (v <= 0 || !bufferFree)
	    break;
	if (!BSDischargeStream((word) v))
	    break;
    }
    /*
     * The library's writer notifier does not run again from inside its
     * own (what the discharge told it, while it wrote, was lost): the
     * room made is told here, from the interrupt or the next write.
     */
    if (sd->SD_writer.SSD_sem.Sem_value > 0) {
	StreamWriteDataNotify(sd);
	v = sd->SD_reader.SSD_sem.Sem_value;
	if (v > 0 && bufferFree)
	    (void) BSDischargeStream((word) v);
    }
}

/*
 * BSStartTimeout: the writer wrote nothing for a while and the DSP is
 * not running (a sample shorter than the buffer, or its last bytes): the
 * rest of the buffer is silence and the DSP plays it.
 */
static void BSStartTimeout(word data, dword tick)
{
    (void) tick;
    ghal_crit_enter();
    if (data == writeGeneration && !dacStatus && secBuf.ptr && streamSegment &&
	bufferFree && bufferFree < bufferLen) {
	BSFillRest(bufferFree);
	bufferFree = 0;
	BSAutoInitStart();
    }
    ghal_crit_leave();
}

/*
 * SBDDACReadNotification: count bytes on the stream, moved into the
 * secondary buffer as far as it goes; the notification is acknowledged,
 * so the next write tells again.
 */
void _pascal SBDDACReadNotification(word data, word count, word side)
{
    StreamData *sd;
    word id;
    TimerHandle th;

    (void) data;
    (void) side;
    if (count) {
	dataOnStream = count;
	BSPumpStream();
    }
    /* sendAck */
    if (notifyStream) {
	ghal_crit_enter();
	sd = StreamDataOf(notifyStream);
	sd->SD_reader.SSD_data.SN_ack = 0;
	sd->SD_state &= (byte) ~SS_RDATA;
	ghal_crit_leave();
    }
    writeGeneration++;
    if (!dacStatus && secBuf.ptr && bufferFree && bufferFree < bufferLen) {
	th = TimerStart(TIMER_ROUTINE_ONE_SHOT,
			TimerRoutineOptr(BSStartTimeout), BS_START_TIMEOUT,
			writeGeneration, 0, &id);
	if (th)
	    HandleModifyOwner(th, GeodeGetCodeProcessHandle());
    }
}
