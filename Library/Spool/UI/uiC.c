/*
 * uiC.c -- after uiC.asm, the C stub SPOOLSETDOCSIZE of SpoolSetDocSize
 * (uiSpoolSummons*.asm).  On Port32 the routine takes the stub's
 * parameters (spoolC.h), so the stub is the same routine under a second
 * name, exported with the UI module; until then its entry is skipped
 * (spool32.gp).
 */
#include "spoolLocal.h"
