/*
 * dosapplMain.c -- running a DOS program from GEOS (after
 * dosapplMain.asm).
 *
 * The asm DosExec shut GEOS down, had the loader run the program and
 * start GEOS again afterwards.  Port32: no DosExec yet.  The 32-bit
 * hosts have no such loader restart (on dos32 Loader32 would need it, on
 * Linux a DOS program needs an emulator), so DosExec fails as the asm
 * did when it could not run the program, with ERROR_UNSUPPORTED_FUNCTION;
 * the callers (GeoManager's DOS launchers and file transfer) report it.
 */
#include "kernelC.h"
#include <system.h>
#include <file.h>

word _cdecl
DosExec(const char *prog, DiskHandle progDisk, const char *arguments,
	const char *execDir, DiskHandle execDisk, DosExecFlags flags)
{
    (void) prog; (void) progDisk; (void) arguments;
    (void) execDir; (void) execDisk; (void) flags;
    ThreadSetError(ERROR_UNSUPPORTED_FUNCTION);
    return ERROR_UNSUPPORTED_FUNCTION;
}
