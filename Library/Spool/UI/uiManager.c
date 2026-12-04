/*
 * uiManager.c -- after uiManager.asm, which includes the UI module of
 * the spooler: the PrintControl (uiPrintControl*.asm), the SpoolSummons
 * (uiSpoolSummons*.asm), the PageSizeControl (uiPageSizeCtrl.asm), their
 * classes (PrintControlClass, SpoolSummonsClass, SpoolChangeClass,
 * PageSizeControlClass, SizeVerifyDialogClass) and uiC.c.  Port32: the
 * module's files are C files beside their asm files; ported so far: the
 * PageSizeControl (uiPageSizeCtrl.goc, with SpoolSetDocSize) and the
 * SpoolSummons with SpoolChangeClass (uiSpoolSummons.goc,
 * uiSpoolSummonsExternal.goc, uiSpoolSummonsPrint.goc,
 * uiSpoolSummonsUtils.goc; SizeVerifyDialogClass is declared there, its
 * methods come with the PrintControl).
 */
#include "spoolLocal.h"
