/*
 * processManager.c -- after processManager.asm, which only includes the
 * files of the Process module; they are C files beside their asm files.
 * With the build options of the default spooler (spoolConstant.def,
 * local.mk) processLabel.asm (_LABELS) and processDualThread.asm
 * (_DUAL_THREADED_PRINTING) are not assembled: see processLabel.c and
 * processDualThread.c.  processControlPanel.asm (the printer control
 * panel) comes with the spooler's UI.
 */
#include "spoolLocal.h"
