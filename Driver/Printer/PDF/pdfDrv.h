/*
 * pdfDrv.h -- the native PDF printer driver (pdf.drvr) in C: the common
 * printer driver code (PrintCom/) and pdf.lib, which writes the PDF.
 * The per-job context of pdf.lib is in PS_expansionInfo.
 */
#ifndef PDFDRV_H
#define PDFDRV_H

#include "printcom.h"
#include <Internal/spoolInt.h>
#include <pdf.h>

extern PrintRoutine PrintSetPageTransform, PrintGString, PrintGetOutputFormat;

#endif
