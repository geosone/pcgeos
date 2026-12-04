/*
 * uiManager.c -- after uiManager.asm, which includes the UI module of
 * the spooler: the PrintControl (uiPrintControl*.asm), the SpoolSummons
 * (uiSpoolSummons*.asm), the PageSizeControl (uiPageSizeCtrl.asm), their
 * classes (PrintControlClass, SpoolSummonsClass, SpoolChangeClass,
 * PageSizeControlClass, SizeVerifyDialogClass) and uiC.c.  Port32: the
 * module is not ported yet (spoolLocal.h); its files will be C files
 * beside their asm files.
 */
#include "spoolLocal.h"
