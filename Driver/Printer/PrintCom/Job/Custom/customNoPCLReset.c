/*
 * customNoPCLReset.c -- PrintExitNoPCLReset (the C port of
 * customNoPCLReset.asm): the custom exit of the JEDI's PCL jobs.  The
 * serial port power timing of the JEDI makes the reset at the end of a job
 * a problem, so none is sent (the asm jumps to the end of PrintEndJob).
 */
#include "printcom.h"
#include "printcomDriver.h"

Boolean PrintExitNoPCLReset(PState *ps)
{
    (void) ps;
    return FALSE;
}
