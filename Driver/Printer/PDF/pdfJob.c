/*
 * pdfJob.c -- the job and page routines of the PDF printer driver (the
 * C port of pdfJob.asm): a job is a PDF document of pdf.lib, whose
 * context handle is in PS_expansionInfo.
 */
#include "pdfDrv.h"

/* PrintStartJob: only a spooler file stream; the paper path, then the
 * document on the spooler's stream with the page size */
Boolean PrintStartJob(PState *ps, DriverRegs *r)
{
    MemHandle h;

    (void) r;
    ps->PS_expansionInfo = 0;
    if (PS_JOB_PARAMS(ps)->JP_portInfo.PPI_type != PPT_FILE)
	return TRUE;
    ps->PS_printerType = ps->PS_deviceInfo->PI_type;
    ps->PS_printerSmart = ps->PS_deviceInfo->PI_smarts;
    (void) PrintSetPaperPath(ps, r);
    h = PDFCREATE(ps->PS_streamToken, ps->PS_streamStrategy,
		  ps->PS_customWidth, ps->PS_customHeight);
    if (!h)
	return TRUE;
    ps->PS_expansionInfo = h;
    return FALSE;
}

/* PrintEndJob: finish the document and free the context */
Boolean PrintEndJob(PState *ps, DriverRegs *r)
{
    MemHandle h = ps->PS_expansionInfo;

    (void) r;
    ps->PS_expansionInfo = 0;
    return PDFDESTROY(h) != 0;		/* PDF_FINISH_FAILED */
}

/* PrintStartPage: begin a page */
Boolean PrintStartPage(PState *ps, DriverRegs *r)
{
    (void) r;
    return PDFSTARTPAGE(ps->PS_expansionInfo) != 0;
}

/* PrintEndPage: close the page */
Boolean PrintEndPage(PState *ps, DriverRegs *r)
{
    (void) r;
    return PDFENDPAGE(ps->PS_expansionInfo) != 0;
}
