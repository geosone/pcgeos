/*
 * libC.c -- after libC.asm, the C stubs of the library module
 * (SPOOLGETDEFAULTPAGESIZEINFO ... SPOOLCREATESPOOLFILE).  On Port32 the
 * routines are C already (libPaper.c, libPrinter.c, libMisc.c) and take
 * the stubs' parameters (spoolC.h), so the stubs are the same routines
 * under a second name: the "export X as SPOOLX" lines of spool32.gp.
 * Nothing is left to do here.
 */
#include "spoolLocal.h"
