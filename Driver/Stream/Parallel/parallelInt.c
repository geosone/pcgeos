/*
 * parallelInt.c -- the parallel driver's interrupt code and the rest
 * of its resident code (parallelInt.asm): sending a byte, the
 * interrupt, the first byte (ParallelNotify), errors and their
 * debouncing, the watchdog, suspend, and the thread of a port without
 * an interrupt (dos32).
 *
 * Sending a byte: dos32 puts it on the port and strobes it once the
 * printer is not busy (with the asm's polling and its delay); the
 * other hosts give it to ghal_parallel, whose thread writes it to the
 * device or file -- a full ring keeps it for the next interrupt.
 */
#include "parallel.h"

/* --------------------------------------------------------- the port */

/* the control register (and PPD_ctrl) */
void ParallelWriteCtrl(ParallelPortData *ppd, byte ctrl)
{
    ppd->PPD_ctrl = ctrl;
#ifdef GEOS_HOST_DOS32
    ghal_io_out8((word) (ppd->PPD_base + PP_ctrl), ctrl);
#endif
}

/*
 * ParallelCheckError: the port's status, the error bits inverted as
 * ParallelError has them (PE_OFFLINE is PS_SELECT, PE_ERROR is
 * PS_ERROR), PS_BUSY set if it is not busy; masked by PPD_errMask.
 * Callers test it against PARALLEL_ERROR.
 */
word ParallelCheckError(ParallelPortData *ppd)
{
    word st;

#ifdef GEOS_HOST_DOS32
    if (ppd->PPD_irq == 1)
	return PS_BUSY;			/* DOS's device: nothing to see */
    st = (word) (ghal_io_in8((word) (ppd->PPD_base + PP_status)) ^
		 (PS_SELECT | PS_ERROR));
#else
    unsigned h;

    if (!ppd->PPD_host)
	return PS_BUSY;
    h = ghal_parallel_status(ppd->PPD_host);
    st = PS_BUSY;
    if (h & GHAL_PARALLEL_BUSY)
	st &= ~PS_BUSY;
    if (h & GHAL_PARALLEL_OFFLINE)
	st |= PE_OFFLINE;
    if (h & GHAL_PARALLEL_NOPAPER)
	st |= PE_NOPAPER;
    if (h & GHAL_PARALLEL_ERROR)
	st |= PE_ERROR;
    if (h & GHAL_PARALLEL_FAILED)
	st |= PE_FATAL | PE_ERROR;
#endif
    return (word) (st & ppd->PPD_errMask);
}

#ifdef GEOS_HOST_DOS32
static word delayLoops;

/*
 * ParallelSendByte: the byte to the printer once it is not busy (or
 * an error was seen ERROR_CONFIRM_COUNT times, or the timeout ran
 * out); TRUE if it was not sent
 */
static Boolean ParallelSendByte(ParallelPortData *ppd, byte b)
{
    word base = ppd->PPD_base;
    volatile word d;

    ghal_io_out8(base, b);
    ppd->PPD_lastSent = b;
    ppd->PPD_counter = (sbyte) ppd->PPD_timeout;
    for (;;) {
	byte st = (byte) ((ghal_io_in8((word) (base + PP_status)) ^
			   (PS_SELECT | PS_ERROR)) & ppd->PPD_errMask);

	if (!(st & (PARALLEL_ERROR & 0xff))) {
	    if (st & PS_BUSY)
		break;			/* ready */
	    ppd->PPD_errCount = ERROR_CONFIRM_COUNT;
	    if (ppd->PPD_counter > 0)
		continue;
	}
	if (!--ppd->PPD_errCount)
	    return TRUE;
    }
    ghal_crit_enter();			/* no stretched pulse */
    ghal_io_out8((word) (base + PP_ctrl), (byte) (ppd->PPD_ctrl | PC_STROBE));
    for (d = 0; d < delayLoops; d++)
	;
    ghal_io_out8((word) (base + PP_ctrl), ppd->PPD_ctrl);
    ghal_crit_leave();
    ppd->PPD_counter = (sbyte) ppd->PPD_timeout;
    return FALSE;
}

/* the strobe's length from the CPU's speed (SGIT_CPU_SPEED / 10) */
void ParallelSetDelay(word speed)
{
    delayLoops = (word) (1 + (speed > 15 ? 15 : speed) * 4);
}
#else
static Boolean ParallelSendByte(ParallelPortData *ppd, byte b)
{
    ppd->PPD_lastSent = b;
    ppd->PPD_counter = (sbyte) ppd->PPD_timeout;
    if (!ppd->PPD_host)
	return TRUE;
    if (ghal_parallel_status(ppd->PPD_host) & GHAL_PARALLEL_FAILED)
	return TRUE;
    if (ghal_parallel_write(ppd->PPD_host, &b, 1) != 1)
	ppd->PPD_pending = TRUE;	/* the next interrupt sends it */
    return FALSE;
}
#endif

/* ------------------------------------------------------- the errors */

/*
 * ParallelDebounce: an error seen while sending: looked at again every
 * DEBOUNCE_INTERVAL ticks while the timeout runs; gone, the byte goes
 * again (a routine timer: interrupt code)
 */
static void ParallelDebounce(word data, dword tick)
{
    ParallelPortData *ppd = ParallelGetPortData(data);
    word id;

    (void) tick;
    if (!ppd || ppd->PPD_counter <= 0)
	return;
    if (ParallelCheckError(ppd) & PARALLEL_ERROR) {
	TimerHandle th = TimerStart(TIMER_ROUTINE_ONE_SHOT,
				    TimerRoutineOptr(ParallelDebounce),
				    DEBOUNCE_INTERVAL, data, 0, &id);

	if (th)
	    HandleModifyOwner(th, GeodeGetCodeProcessHandle());
	return;
    }
    (void) ParallelSendByte(ppd, ppd->PPD_lastSent);
}

static void ParallelErrorHandler(ParallelPortData *ppd)
{
    ppd->PPD_errCount = ERROR_CONFIRM_COUNT;
    ParallelDebounce(ppd->PPD_portNum, 0);
}

/* ParallelSendAndNotify: the byte sent, the writer told of the room;
 * TRUE if it was not sent (debounced) */
Boolean ParallelSendAndNotify(ParallelPortData *ppd, byte b)
{
    StreamData *sd;

    if (ParallelSendByte(ppd, b)) {
	ParallelErrorHandler(ppd);
	return TRUE;
    }
    sd = StreamDataOf(ppd->PPD_stream);
    if (sd->SD_writer.SSD_data.SN_type != SNM_NONE)
	StreamWriteDataNotify(sd);
    return FALSE;
}

/* ParallelDoRestart: the last byte again, interrupts on again */
Boolean ParallelDoRestart(ParallelPortData *ppd)
{
    if (ParallelSendAndNotify(ppd, ppd->PPD_lastSent))
	return TRUE;
    if (ParallelUsesInts(ppd))
	ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl | PC_IEN));
    return FALSE;
}

/* ---------------------------------------------------- the interrupt */

/*
 * ParallelNotify: the stream's reader special data notifier: the
 * first byte of a run of output goes out here, the rest by interrupts
 * (the notifier is off until the stream is empty again)
 */
word _pascal ParallelNotify(word data, word value, word side)
{
    ParallelPortData *ppd = ParallelGetPortData(data);
    StreamData *sd;
    byte b;

    (void) value;
    (void) side;
    if (!ppd || !ppd->PPD_stream)
	return 0;
    sd = StreamDataOf(ppd->PPD_stream);
    if (StreamGetByteNB(sd, &b))
	return 0;
    sd->SD_reader.SSD_data.SN_type = SNM_NONE;
    (void) ParallelSendAndNotify(ppd, b);
    return 0;				/* (taken already) */
}

/* the stream ran empty: the next write goes through ParallelNotify; a
 * lingering close may go on */
static void ParallelOutputComplete(ParallelPortData *ppd, StreamData *sd)
{
    sd->SD_reader.SSD_data.SN_type = SNM_ROUTINE;
    ppd->PPD_counter = 0;
    if ((sd->SD_state & SS_LINGERING) && !sd->SD_useCount)
	KSemV(&sd->SD_closing);
}

/* ParallelInt: the printer took a byte: the next one */
static void ParallelInt(ParallelPortData *ppd)
{
    StreamData *sd;
    byte b;
    word n = 1;

    if (!(ppd->PPD_ctrl & PC_IEN) || !ppd->PPD_stream)
	return;
    sd = StreamDataOf(ppd->PPD_stream);
#ifndef GEOS_HOST_DOS32
    if (!ppd->PPD_host)
	return;
    if (ppd->PPD_pending) {
	if (ghal_parallel_write(ppd->PPD_host, &ppd->PPD_lastSent, 1) != 1)
	    return;
	ppd->PPD_pending = FALSE;
    }
    /* as many as the host's ring takes */
    n = (word) ghal_parallel_room(ppd->PPD_host);
    if (!n)
	return;
#endif
    while (n--) {
	if (StreamGetByteNB(sd, &b)) {
	    ParallelOutputComplete(ppd, sd);
	    return;
	}
	if (ParallelSendByte(ppd, b)) {
	    ParallelErrorHandler(ppd);
	    return;
	}
#ifndef GEOS_HOST_DOS32
	if (ppd->PPD_pending)
	    break;
#endif
    }
    if (sd->SD_writer.SSD_data.SN_type != SNM_NONE)
	StreamWriteDataNotify(sd);
}

#ifdef GEOS_HOST_DOS32
/* a GHAL_IRQ_HW line of a vector (an interrupt of IRQ 7 that the PIC
 * does not have in service is spurious) */
void ParallelVectorInt(void *vector)
{
    ParallelVectorData *vd = vector;

    if (vd->PVD_irq == SDI_PARALLEL) {
	ghal_io_out8(0x20, 0x0b);	/* read the in-service register */
	if (!(ghal_io_in8(0x20) & 0x80))
	    return;
    }
    if (vd->PVD_port)
	ParallelInt(vd->PVD_port);
}
#else
/* GHAL_IRQ_PARALLEL: some port's host took bytes */
void ParallelHostInt(void *port)
{
    ParallelInt(port);
}
#endif

/* -------------------------------------------------------- watchdog */

/*
 * ParallelWatchdog: every second: a port whose byte has not gone for
 * its timeout gets an error (PE_TIMEOUT, or what the port shows); a
 * port with an error is restarted once it is gone
 */
void ParallelWatchdog(word data, dword tick)
{
    word i;

    (void) data;
    (void) tick;
    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	ParallelPortData *ppd = &lpt[i];
	word err;
	DriverRegs r;

	if (!ppd->PPD_base || ppd->PPD_openSem.Sem_value > 0 ||
	    !ppd->PPD_counter)
	    continue;
	if (ppd->PPD_counter > 0) {
	    if (--ppd->PPD_counter)
		continue;
	    if (!ParallelUsesInts(ppd))
		continue;		/* the thread sees it */
	    err = ParallelCheckError(ppd);
	    if (err & PARALLEL_ERROR) {
		ppd->PPD_counter = -1;
		err &= PARALLEL_ERROR;
	    } else
		err = PE_TIMEOUT;
	    ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl & ~PC_IEN));
	    if (!ppd->PPD_stream)
		continue;
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = (dword) STREAM_READ;
	    r.DR_bx = ppd->PPD_stream;
	    r.DR_cx = err;
	    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
	    continue;
	}
	/* < 0: an error; restart once it is gone */
	if (ParallelUsesInts(ppd) &&
	    !(ParallelCheckError(ppd) & PARALLEL_ERROR)) {
	    ppd->PPD_counter = 0;
	    (void) ParallelDoRestart(ppd);
	}
    }
}

/* -------------------------------------------------- suspend */

Boolean ParallelSuspend(void)
{
    word i;

    ghal_crit_enter();
    for (i = 0; i < PARALLEL_NUM_PORTS; i++)
	if (lpt[i].PPD_base && ParallelUsesInts(&lpt[i])) {
	    ParallelWriteCtrl(&lpt[i], (byte) (lpt[i].PPD_ctrl & ~PC_IEN));
	    lpt[i].PPD_counter = 0;
	}
    ghal_crit_leave();
    return FALSE;
}

void ParallelUnsuspend(void)
{
    word i;

    for (i = 0; i < PARALLEL_NUM_PORTS; i++) {
	ParallelPortData *ppd = &lpt[i];

	if (!ppd->PPD_base || !ParallelUsesInts(ppd) ||
	    ppd->PPD_openSem.Sem_value > 0 || !ppd->PPD_stream)
	    continue;
	/* the next byte, if any (no resend) */
	{
	    byte b;

	    if (StreamGetByteNB(StreamDataOf(ppd->PPD_stream), &b))
		ParallelWriteCtrl(ppd, (byte) (ppd->PPD_ctrl | PC_IEN));
	    else {
		ppd->PPD_lastSent = b;
		(void) ParallelDoRestart(ppd);
	    }
	}
    }
}

/* ------------------------------------------- the thread (dos32) */

#ifdef GEOS_HOST_DOS32
/* the error to the stream's reader side (the spooler's notifier) */
static void ParallelPostError(ParallelPortData *ppd, word err)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (dword) STREAM_READ;
    r.DR_bx = ppd->PPD_stream;
    r.DR_cx = err;
    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
}

/* level 1: DOS's device LPTn does the work */
static void ParallelThreadDOS(ParallelPortData *ppd)
{
    char name[5] = { 'L', 'P', 'T', 0, 0 };
    byte buf[128];
    FileHandle fh;
    DriverRegs r;

    name[3] = (char) ('1' + ppd->PPD_biosNum);
    KSemV(&ppd->PPD_sem);
    fh = FileOpen(name, FILE_ACCESS_RW | FILE_DENY_RW);
    if (!fh) {
	ppd->PPD_counter = 0;
	ParallelPostError(ppd, PE_TIMEOUT | PE_FATAL);
	return;
    }
    for (;;) {
	Boolean carry;

	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_BLOCK;
	r.DR_bx = ppd->PPD_stream;
	r.DR_cx = sizeof(buf);
	r.DR_dsSi = buf;
	carry = StreamStrategy(DR_STREAM_READ, &r);
	if ((carry && (word) r.DR_ax != STREAM_SHORT_READ_WRITE) ||
	    !(word) r.DR_cx)
	    break;
	if (FileWrite(fh, buf, (word) r.DR_cx, FALSE) != (word) r.DR_cx) {
	    (void) FileClose(fh, TRUE);
	    ppd->PPD_counter = 0;
	    ParallelPostError(ppd, PE_TIMEOUT | PE_FATAL);
	    return;
	}
    }
    (void) FileClose(fh, TRUE);
}

/*
 * level 0: the port polled by the thread (the asm called the BIOS's
 * int 17h, which polls it the same way); an error is posted and waited
 * out, the byte sent again
 */
static void ParallelThreadPoll(ParallelPortData *ppd)
{
    StreamData *sd = StreamDataOf(ppd->PPD_stream);
    DriverRegs r;
    byte b;

    KSemV(&ppd->PPD_sem);
    for (;;) {
	if (StreamGetByteNB(sd, &b)) {
	    if (sd->SD_state & (SS_LINGERING | SS_NUKING))
		return;
	    ppd->PPD_counter = 0;
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = STREAM_BLOCK;
	    r.DR_bx = ppd->PPD_stream;
	    if (StreamStrategy(DR_STREAM_READ_BYTE, &r))
		return;
	    b = (byte) r.DR_ax;
	} else
	    StreamWriteDataNotify(sd);
	while (ParallelSendByte(ppd, b)) {
	    word err = ParallelCheckError(ppd) & PARALLEL_ERROR;

	    ParallelPostError(ppd, err ? err : PE_TIMEOUT);
	    ppd->PPD_ctrl &= ~PC_IEN;
	    ppd->PPD_counter = 0;
	    /* until the error is gone and (a timeout) the port restarted */
	    while (!(sd->SD_state & SS_NUKING) &&
		   ((ParallelCheckError(ppd) & PARALLEL_ERROR) ||
		    (!err && !ppd->PPD_counter)))
		TimerSleep(DEBOUNCE_INTERVAL);
	    if (sd->SD_state & SS_NUKING)
		return;
	    if (!(ppd->PPD_ctrl & PC_IEN))
		break;			/* no resend */
	    ppd->PPD_ctrl &= ~PC_IEN;
	}
    }
}

static word ParallelThread(word data)
{
    ParallelPortData *ppd = ParallelGetPortData(data);
    StreamData *sd = StreamDataOf(ppd->PPD_stream);

    ghal_crit_enter();
    sd->SD_useCount++;
    ghal_crit_leave();
    if (ppd->PPD_irq)
	ParallelThreadDOS(ppd);
    else
	ParallelThreadPoll(ppd);
    ppd->PPD_thread = 0;
    ghal_crit_enter();
    if (!--sd->SD_useCount)
	KSemV(&sd->SD_closing);
    ghal_crit_leave();
    return 0;
}

/* ParallelStartThread: the port's thread, running; TRUE if none */
Boolean ParallelStartThread(ParallelPortData *ppd)
{
    ppd->PPD_sem.Sem_value = 0;
    ppd->PPD_thread = ThreadCreate(PRIORITY_LOW, ppd->PPD_portNum,
				   ParallelThread, 2048,
				   GeodeGetCodeProcessHandle());
    if (!ppd->PPD_thread)
	return TRUE;
    (void) KSemP(&ppd->PPD_sem, SEM_FOREVER);
    ppd->PPD_sem.Sem_value = 1;
    return FALSE;
}
#else
Boolean ParallelStartThread(ParallelPortData *ppd)
{
    (void) ppd;
    return TRUE;
}
#endif
