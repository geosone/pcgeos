/*
 * pdfInfo.c -- the device and paper routines of the PDF printer (the C
 * port of pdfInfo.asm): a file with no margins, the paper the job's
 * size, one tray and no print UI.
 */
#include "pdfDrv.h"
#include <string.h>

/* PrintGetOutputFormat: ax = POF_PDF */
Boolean PrintGetOutputFormat(PState *ps, DriverRegs *r)
{
    (void) ps;
    r->DR_ax = POF_PDF;
    return FALSE;
}

/* PrintGetMainUI, PrintGetOptionsUI: no UI (cx:dx 0) */
Boolean PrintGetMainUI(PState *ps, DriverRegs *r)
{
    (void) ps;
    r->DR_cx = 0;
    r->DR_dx = 0;
    return FALSE;
}

Boolean PrintGetOptionsUI(PState *ps, DriverRegs *r)
{
    return PrintGetMainUI(ps, r);
}

/* PrintEvalUI: es:si = the JobParameters; tray 1, the normal output */
Boolean PrintEvalUI(PState *ps, DriverRegs *r)
{
    PrintDriverUIData *ui =
	(PrintDriverUIData *) ((JobParameters *) r->DR_esSi)->JP_printerData;

    (void) ps;
    ui->PUID_paperInput = (PaperInputOptions) (ASF_TRAY1 << PIO_ASF_OFFSET);
    ui->PUID_paperOutput = 0;
    return FALSE;
}

Boolean PrintStuffUI(PState *ps, DriverRegs *r)
{
    (void) ps;
    (void) r;
    return FALSE;
}

/* PrintGetMargins: none */
Boolean PrintGetMargins(PState *ps, DriverRegs *r)
{
    (void) ps;
    r->DR_ax = r->DR_si = r->DR_cx = r->DR_dx = 0;
    return FALSE;
}

/* PrintGetPrintArea: the whole page of the job */
Boolean PrintGetPrintArea(PState *ps, DriverRegs *r)
{
    r->DR_ax = r->DR_si = 0;
    r->DR_cx = ps->PS_customWidth;
    r->DR_dx = ps->PS_customHeight;
    return FALSE;
}

/* PrintGetPaperPath: al, ah = the PState's input and output */
Boolean PrintGetPaperPath(PState *ps, DriverRegs *r)
{
    r->DR_ax = (word) (ps->PS_paperInput | (ps->PS_paperOutput << 8));
    return FALSE;
}

/* PrintSetPaperPath: tray 1, the normal output, no margins */
Boolean PrintSetPaperPath(PState *ps, DriverRegs *r)
{
    (void) r;
    ps->PS_paperInput = (PaperInputOptions) (ASF_TRAY1 << PIO_ASF_OFFSET);
    ps->PS_paperOutput = 0;
    memset(&ps->PS_currentMargins, 0, sizeof(ps->PS_currentMargins));
    return FALSE;
}
