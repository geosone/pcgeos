/*
 * libPrintControl.c -- after libPrintControl.asm, which libManager.asm
 * does not include: it is not assembled.  Its routines are older forms
 * of what libPaper.asm and libMisc.asm have (SpoolGetPageSize,
 * SpoolConvertToPaperSizes, SpoolGetPaperSizeString on tables that are
 * gone; SpoolCreateSpoolFile, which is libMisc.c's).  Nothing is in use.
 */
#include "spoolLocal.h"
