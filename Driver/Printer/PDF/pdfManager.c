/*
 * pdfManager.c -- the native PDF printer driver (the C port of
 * pdfManager.asm): the admin routines, the escapes and the routines a
 * PDL printer does not have.
 *
 * The spooler owns the output stream; pdf.lib owns the job's context
 * (PS_expansionInfo).  The driver has no job globals.
 */
#include "pdfDrv.h"

/* PrintInit, PrintExit, PrintInitStream: nothing to do */
Boolean PrintInit(DriverRegs *r)
{
    (void) r;
    return FALSE;
}

Boolean PrintExit(DriverRegs *r)
{
    (void) r;
    return FALSE;
}

Boolean PrintInitStream(PState *ps)
{
    (void) ps;
    return FALSE;
}

/* escCodes: the page transform, the gstrings and the output format */
const PrintEscEntry printEscTable[] = {
    { DR_PRINT_ESC_SET_PAGE_TRANSFORM, PrintSetPageTransform },
    { DR_PRINT_ESC_PRINT_GSTRING, PrintGString },
    { DR_PRINT_ESC_GET_OUTPUT_FORMAT, PrintGetOutputFormat }
};
const word printNumEscapes = sizeof(printEscTable) / sizeof(printEscTable[0]);

/* PrintSwath and the text routines: a PDL printer takes gstrings only;
 * they fail (the carry) */
static Boolean Unsupported(PState *ps, DriverRegs *r)
{
    (void) ps;
    (void) r;
    return TRUE;
}

Boolean PrintSwath(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintText(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintRaw(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintStyleRun(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintSetFont(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintSetCursor(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintGetCursor(PState *ps, DriverRegs *r) { return Unsupported(ps, r); }
Boolean PrintGetLineSpacing(PState *ps, DriverRegs *r)
{
    return Unsupported(ps, r);
}
Boolean PrintSetLineSpacing(PState *ps, DriverRegs *r)
{
    return Unsupported(ps, r);
}
