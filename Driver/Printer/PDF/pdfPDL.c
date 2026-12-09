/*
 * pdfPDL.c -- the escapes of the PDF printer (the C port of pdfPDL.asm):
 * DR_PRINT_ESC_SET_PAGE_TRANSFORM and DR_PRINT_ESC_PRINT_GSTRING.
 */
#include "pdfDrv.h"

/* PrintSetPageTransform: DR_dsSi = the TransMatrix */
Boolean PrintSetPageTransform(PState *ps, DriverRegs *r)
{
    return PDFSETTRANSFORM(ps->PS_expansionInfo,
			   (const TransMatrix *) r->DR_dsSi) != 0;
}

/* PrintGString: cx = GSControl, si = the gstring; ax = the GSRetType.
 * The carry is clear, as in the asm (a fault is only a warning). */
Boolean PrintGString(PState *ps, DriverRegs *r)
{
    r->DR_ax = PDFGSTRING(ps->PS_expansionInfo, (GStateHandle) r->DR_si,
			  r->DR_cx);
    return FALSE;
}
