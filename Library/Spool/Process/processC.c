/*
 * processC.c -- after processC.asm, the C stubs of the process module
 * (SPOOLDELJOB, SPOOLINFO, SPOOLHURRYJOB, SPOOLDELAYJOB,
 * SPOOLMODIFYPRIORITY, SPOOLVERIFYPRINTERPORT).  On Port32 the routines
 * are C already (processQueue.c, processPort.c) and take the stubs'
 * parameters (spoolC.h; SpoolInfo the SpoolInfoParams), so the stubs
 * are the same routines under a second name: the "export X as SPOOLX"
 * lines of spool32.gp.  Nothing is left to do here.
 */
#include "spoolLocal.h"
