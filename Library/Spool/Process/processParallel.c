/*
 * processParallel.c -- the parallel port (the C port of
 * processParallel.asm), through the parallel port driver
 * (parallel.geo, Internal/parallDrFn.h): opening it, checking that the
 * printer is ready, the driver's errors, SpoolVerifyPrinterPort's test.
 *
 * The driver's strategy routine is kept in parallelStrategy for the
 * error notifications (spoolVariable.c), as the asm kept it in dgroup.
 * Whether a printer is there and how the port is driven (interrupt or
 * thread) is the driver's business: on Port32 the driver goes through
 * the host (GHAL); the interrupt level the verify test may switch to
 * (DR_PARALLEL_SET_INTERRUPT, the [parallel] key of the port) only
 * means something to a driver on a PC's hardware.
 */
#include "spoolLocal.h"
#include <string.h>

#define PARALLEL_PARAMS(j) \
    ((j)->SJI_info.JP_portInfo.PPI_params.PP_parallel)

/* Call: the driver of a queue's port, from the spooler's process */
static Boolean Call(word function, DriverRegs *r)
{
    return parallelStrategy ? parallelStrategy(function, r) : TRUE;
}

/* InitParallelPort: the port opened, the printer ready, the errors to
 * StreamErrorHandler; TRUE and a PortErrors on an error */
Boolean InitParallelPort(SpoolJobInfo *j, word *portError)
{
    word port = (word) PARALLEL_PARAMS(j).PPP_portNum;
    DriverRegs r;

    parallelStrategy = j->SJI_stream;

    /* open the port */
    for (;;) {
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_OPEN_NO_BLOCK;
	r.DR_bx = port;
	r.DR_dx = SPOOL_PARALLEL_BUFFER_SIZE;
	if (!CallPort(j, DR_STREAM_OPEN, &r))
	    break;
	if (SpoolErrorBox(PERROR_PARALLEL_ERR, j->SJI_qHan) != SPOOL_IC_OK) {
	    *portError = PE_PORT_NOT_OPENED;
	    return TRUE;
	}
    }

    /* the printer must not be off line or busy */
    for (;;) {
	memset(&r, 0, sizeof(r));
	r.DR_bx = port;
	CallPort(j, DR_PARALLEL_QUERY, &r);
	if (!(word) r.DR_ax)
	    break;
	if (SpoolErrorBox(PERROR_SOME_PROBLEM, j->SJI_qHan) != SPOOL_IC_OK) {
	    *portError = PE_PORT_INIT_ERROR;	/* open, not ready */
	    return TRUE;
	}
    }

    /* all errors reported, to StreamErrorHandler */
    memset(&r, 0, sizeof(r));
    r.DR_ax = 0;
    r.DR_bx = port;
    CallPort(j, DR_PARALLEL_MASK_ERROR, &r);
    memset(&r, 0, sizeof(r));
    r.DR_ax = (STREAM_EVENT_ERROR << STREAM_TYPE_EVENT_OFFSET) |
	      STREAM_MODE_ROUTINE;
    r.DR_bx = port;
    r.DR_farPtr = (void *) StreamErrorHandler;
    r.DR_bp = j->SJI_qHan;
    CallPort(j, DR_STREAM_SET_NOTIFY, &r);

    /* the printer's timeout */
    memset(&r, 0, sizeof(r));
    r.DR_ax = j->SJI_info.JP_timeout;
    r.DR_bx = port;
    CallPort(j, DR_PARALLEL_TIMEOUT, &r);

    /* the connection for the printer driver */
    memset(&r, 0, sizeof(r));
    r.DR_cx = port;
    r.DR_si = PPT_PARALLEL;
    r.DR_dx = j->SJI_sHan;
    CallPrinter(j, DR_PRINT_SET_STREAM, &r);
    return FALSE;
}

/* ExitParallelPort: closed once the data are out */
void ExitParallelPort(SpoolJobInfo *j)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) STREAM_LINGER;
    r.DR_bx = (word) PARALLEL_PARAMS(j).PPP_portNum;
    CallPort(j, DR_STREAM_CLOSE, &r);
}

/* ThreadDrive: the port to be driven by a thread (interrupt level 0),
 * now and in the ini file */
static void ThreadDrive(word port, DriverStrategy *strategy)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = 0;
    r.DR_bx = port;
    (void) strategy(DR_PARALLEL_SET_INTERRUPT, &r);
    if (port / 2 < 4)
	InitFileWriteInteger("parallel", parallelPortNames[port / 2], 0);
}

static void CloseDiscard(word port, DriverStrategy *strategy)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = port;
    (void) strategy(DR_STREAM_CLOSE, &r);
}

/* VerifyParallelPort: the port opened and a printer answering
 * (DR_PARALLEL_VERIFY); a port that times out is driven by a thread.
 * TRUE if there is some problem. */
Boolean VerifyParallelPort(PrintPortInfo *portInfo, DriverStrategy *strategy)
{
    word port = (word) portInfo->PPI_params.PP_parallel.PPP_portNum;
    DriverRegs r;
    word e, error;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_bx = port;
    r.DR_dx = 10;			/* does not need much */
    if (strategy(DR_STREAM_OPEN, &r)) {
	SpoolErrorBox(SERROR_PORT_BUSY, 0);	/* someone uses it */
	return TRUE;
    }
    for (;;) {
	memset(&r, 0, sizeof(r));
	r.DR_bx = port;
	(void) strategy(DR_PARALLEL_VERIFY, &r);
	e = (word) r.DR_ax;
	if (e & PE_ERROR)
	    error = (e & PE_NOPAPER) ? SERROR_TEST_NO_PAPER
		  : (e & PE_OFFLINE) ? SERROR_TEST_OFFLINE
				     : SERROR_TEST_PARALLEL_ERROR;
	else if (e & PE_TIMEOUT) {
	    /* no answer: let a thread drive it */
	    CloseDiscard(port, strategy);
	    ThreadDrive(port, strategy);
	    return FALSE;
	} else if (e)
	    error = SERROR_TEST_OFFLINE;	/* not connected */
	else {
	    CloseDiscard(port, strategy);
	    return FALSE;
	}
	if (SpoolErrorBox(error, 0) != SPOOL_IC_OK)
	    break;
    }
    /* given up: closed, and driven by a thread rather than leave the
     * user to find out the hard way */
    CloseDiscard(port, strategy);
    ThreadDrive(port, strategy);
    return TRUE;
}

/* ErrorParallelPort: an error of the driver (a ParallelError), the
 * queue locked.  A timeout is retried QI_maxRetry times before the user
 * is told; after a timeout the driver is told to restart.  TRUE if the
 * job is to be aborted (the port is closed then). */
Boolean ErrorParallelPort(ChunkHandle queue, word error)
{
    QueueInfo *q;
    DriverRegs r;
    word e = error, perror, answer = SPOOL_IC_NULL;

    for (;;) {
	q = QUEUE(queue);
	if (e & PE_ERROR)
	    perror = (e & PE_NOPAPER) ? PERROR_NO_PAPER
		   : (e & PE_OFFLINE) ? PERROR_OFF_LINE
				      : PERROR_PARALLEL_ERR;
	else if (e & PE_FATAL)
	    perror = PERROR_FATAL;
	else if (!(e & PE_TIMEOUT))
	    perror = PERROR_OFF_LINE;		/* assume off line */
	else {
	    perror = PERROR_TIMEOUT;
	    if (q->QI_curRetry) {
		q->QI_curRetry--;		/* retry without a word */
		goto restart;
	    }
	    q->QI_curRetry = q->QI_maxRetry;
	}

	/* tell the user, the queue unlocked meanwhile */
	UnlockQueue();
	answer = SpoolErrorBox(perror, queue);
	LockQueue();
	if (answer == SPOOL_IC_DISMISS) {
	    QUEUE(queue)->QI_error = SI_ABORT;
	    CloseParallelPort(queue);
	    return TRUE;
	}
    restart:
	if (perror == PERROR_TIMEOUT) {
	    q = QUEUE(queue);
	    memset(&r, 0, sizeof(r));
	    r.DR_ax = q->QI_resend;
	    r.DR_bx = (word) q->QI_portInfo.PPI_params.PP_parallel.PPP_portNum;
	    (void) Call(DR_PARALLEL_RESTART, &r);
	    return FALSE;
	}
	/* the user says it is fixed: is it? */
	if (answer == SPOOL_IC_NULL)
	    return FALSE;
	memset(&r, 0, sizeof(r));
	r.DR_bx = (word) QUEUE(queue)->QI_portInfo.PPI_params.PP_parallel
							  .PPP_portNum;
	(void) Call(DR_PARALLEL_QUERY, &r);
	e = (word) r.DR_ax;
	if (!(e & (PE_NOPAPER | PE_OFFLINE | PE_ERROR)))
	    return FALSE;
    }
}

/* CloseParallelPort: the port of an aborted job, its data dropped */
void CloseParallelPort(ChunkHandle queue)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = (word) QUEUE(queue)->QI_portInfo.PPI_params.PP_parallel
						      .PPP_portNum;
    (void) Call(DR_STREAM_CLOSE, &r);
}
