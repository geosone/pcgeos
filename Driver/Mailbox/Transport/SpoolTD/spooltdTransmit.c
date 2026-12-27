/*
 * spooltdTransmit.c -- after spooltdTransmit.asm: the transmission.  The
 * message is a spool file and the job parameters of the address; the job
 * is given to the spooler (SpoolAddJob) and the thread waits for the
 * spooler to say how the job ended (MSG_PRINT_STATUS_CHANGE on the list
 * GCNSLT_PRINT_JOB_STATUS, to a queue of the connection; the page
 * changes are the progress).  A cancel of the user comes as a message to
 * the same queue (SpoolTDCancelMessage()) and deletes the job.
 *
 * Port32: the strings are those of spooltdStrings.goc; the connection is
 * the handle of the queue; the progress is the pages (MPT_PAGES, data =
 * total << 16 | page); a body that is a spool file of the spooler's folder
 * is printed where it is (the mailbox deletes it), another file is copied
 * into the folder first (the spooler deletes the copy).  Port32/ABI.md 13he.
 */
#include "spooltdInt.h"
#include <Mailbox/filedd.h>

typedef struct {
    MailboxMessage	msg;
    JobParameters	*job;
    FileDDMaxAppRef	body;
    word		bodyLen;
    word		jobID;
    word		totalPages;
    MailboxError	result;
    const char		*errText;
    Boolean		done;
} Transmission;

#define PRINT_STATUS_MAX_PAGES_UNKNOWN	0

Boolean SpoolTDPrepareForTransport(DriverRegs *r)
{
    r->DR_ax = MBTDPE_OK;
    return FALSE;
}

/* the connection: a queue that hears the jobs of the spooler and the
 * cancel of the user */
Boolean SpoolTDConnect(DriverRegs *r)
{
    QueueHandle q = GeodeAllocQueue();

    SpoolTDListen(q, TRUE);
    MailboxSetCancelAction(ConstructOptr(q, 0), SpoolTDCancelMessage());
    r->DR_si = q;
    return FALSE;
}

Boolean SpoolTDEndConnect(DriverRegs *r)
{
    QueueHandle q = (QueueHandle) r->DR_si;

    SpoolTDListen(q, FALSE);
    MailboxSetCancelAction(NullOptr, 0);
    GeodeFreeQueue(q);
    return FALSE;
}

static void Fail(Transmission *t, MailboxError err, SpoolTDString text)
{
    t->result = err;
    t->errText = SpoolTDLocalString(text);
}

/* the job parameters are the address after the printer name */
static Boolean GetJobParams(Transmission *t, word addr)
{
    word size = 0;
    byte *buf;

    MailboxGetTransAddr(t->msg, addr, NULL, &size);
    if (size < MAXIMUM_PRINTER_NAME_LENGTH + sizeof(JobParameters)) {
	Fail(t, ME_NOT_ENOUGH_MEMORY, STS_INSUFFICIENT_MEMORY);
	return FALSE;
    }
    buf = MBAlloc(size);
    if (!buf) {
	Fail(t, ME_NOT_ENOUGH_MEMORY, STS_INSUFFICIENT_MEMORY);
	return FALSE;
    }
    if (!MailboxGetTransAddr(t->msg, addr, buf, &size)) {
	MBFree(buf);
	Fail(t, ME_NOT_ENOUGH_MEMORY, STS_INSUFFICIENT_MEMORY);
	return FALSE;
    }
    t->job = (JobParameters *) buf;
    memmove(buf, buf + MAXIMUM_PRINTER_NAME_LENGTH, sizeof(JobParameters));
    /* a job that the user cancels at shutdown is not kept */
    t->job->JP_spoolOpts |= SO_SHUTDOWN_ACTION;
    return TRUE;
}

/* the file of the body is the job's: where it is, if it is a spool file of
 * the spooler, else a copy of it */
static Boolean GetBodyAndCopyIfNecessary(Transmission *t)
{
    word len = sizeof(t->body), err;
    char *name;

    err = MailboxGetBodyRef(t->msg, &t->body, &len);
    if (err) {
	Fail(t, err, STS_CANNOT_OPEN);
	return FALSE;
    }
    t->bodyLen = len;
    name = t->body.FMAR_filename;
    if (t->body.FMAR_diskHandle != SP_SPOOL || strchr(name, '\\') ||
	strchr(name, '/')) {
	/* another file: copied into the spooler's folder (the spooler
	 * deletes the copy) */
	FileHandle fh;
	MailboxError e;

	t->job->JP_spoolOpts |= SO_DELETE;
	FilePushDir();
	FileSetStandardPath(SP_SPOOL);
	fh = SpoolCreateSpoolFile(t->job->JP_fname);
	if (!fh) {
	    FilePopDir();
	    e = ME_INSUFFICIENT_DISK_SPACE;
	    Fail(t, e, STS_CANNOT_COPY);
	    MailboxDoneWithBody(t->msg, &t->body, t->bodyLen);
	    return FALSE;
	}
	FileClose(fh, FALSE);
	err = FileCopy(name, t->job->JP_fname, t->body.FMAR_diskHandle,
		       SP_SPOOL);
	FilePopDir();
	if (err) {
	    Fail(t, err == ERROR_SHORT_READ_WRITE ? ME_INSUFFICIENT_DISK_SPACE :
		 ME_CANNOT_OPEN_MESSAGE_FILE, STS_CANNOT_COPY);
	    MailboxDoneWithBody(t->msg, &t->body, t->bodyLen);
	    return FALSE;
	}
    } else {
	/* (the mailbox deletes it after the transmission: not the spooler) */
	t->job->JP_spoolOpts &= ~SO_DELETE;
    }
    return TRUE;
}

/* the progress: the page the spooler prints of the pages of the job */
static void ReportPage(Transmission *t, word page)
{
    if (!t->totalPages) {
	SpoolInfoParams p;

	p.SIP_jobParams.SIJP_jobID = t->jobID;
	if (SpoolInfo(SIT_JOB_INFO, &p) == SPOOL_OPERATION_SUCCESSFUL) {
	    JobStatus *s = MemLock(p.SIP_jobParams.SIJP_retBlock);

	    if (s->JS_printing == SJP_PRINTING)
		t->totalPages = s->JS_totalPage;
	    MemFree(p.SIP_jobParams.SIJP_retBlock);
	}
    }
    if (t->totalPages)
	MailboxReportProgress(4 /* MPT_PAGES */,
			      ((unsigned long long) t->totalPages << 16) | page,
			      0);
}

/* the spooler says: a page, the job is done, canceled, or had an error;
 * the user says (SpoolTDCancelMessage()): delete the job */
static void Process(Transmission *t, EventHandle ev)
{
    optr dest;
    Message m = ObjGetMessageInfo(ev, &dest);
    const StatusChangeParams *d;
    dword psize;
    int psc;
    word page;

    d = ObjGetMessageParams(ev, &psize);
    if (m == SpoolTDCancelMessage()) {
	ObjFreeMessage(ev);
	(void) SpoolDelJob(t->jobID);
	return;
    }
    if (m != SpoolTDStatusChangeMessage() || !d || psize < sizeof(*d) ||
	d->jobID != t->jobID) {
	ObjFreeMessage(ev);
	return;
    }
    psc = d->type;
    page = d->data;
    ObjFreeMessage(ev);
    switch (psc) {
    case PSCT_NEW_PAGE:
	ReportPage(t, page);
	break;
    case PSCT_COMPLETE:
	t->done = TRUE;
	break;
    case PSCT_ERROR:
	t->done = TRUE;
	Fail(t, ME_LOST_CONNECTION, STS_PRINTER_ERROR);
	break;
    default:			/* canceled */
	t->done = TRUE;
	Fail(t, ME_USER_CANCELED, STS_CANCELED);
	break;
    }
}

/* DR_cx = the message, DR_ax = the address, DR_si = the connection */
Boolean SpoolTDTransmitMessage(DriverRegs *r)
{
    Transmission t;
    QueueHandle q = (QueueHandle) r->DR_si;
    MailboxDataFormat fmt;

    memset(&t, 0, sizeof(t));
    t.msg = (MailboxMessage) r->DR_cx;
    if (MailboxGetBodyFormat(t.msg, &fmt) != ME_SUCCESS ||
	fmt.MDF_manuf != MANUFACTURER_ID_GEOWORKS ||
	fmt.MDF_id != GMDFID_STREAM_GSTRING) {
	Fail(&t, ME_UNSUPPORTED_BODY_FORMAT, STS_UNSUPPORTED_FORMAT);
    } else if (GetJobParams(&t, (word) r->DR_ax)) {
	if (GetBodyAndCopyIfNecessary(&t)) {
	    t.jobID = SpoolAddJob(t.job);
	    while (!t.done)
		Process(&t, QueueGetMessage(q));
	    MailboxDoneWithBody(t.msg, &t.body, t.bodyLen);
	}
	MBFree(t.job);
    }
    if (t.result) {
	r->DR_ax = t.result;
	r->DR_farPtr = (void *) t.errText;
	return TRUE;
    }
    return FALSE;
}
