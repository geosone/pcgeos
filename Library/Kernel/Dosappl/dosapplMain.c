/*
 * dosapplMain.c -- running a DOS program from GEOS (after
 * dosapplMain.asm).
 *
 * The asm DosExec made the DOS path of the program and of its working
 * directory, mapped the arguments, and had the task driver (NonTS)
 * shut GEOS down, run the program and start GEOS again.  Port32 has no
 * task driver (Driver/Task is obsolete: task switchers), and the 32-bit
 * hosts have no restart: DosExec has the host run the program itself
 * (ghal_exec) while GEOS waits, which is what the shutdown amounted to.
 * Port32/ABI.md 13hk.
 *
 *  - The program: with a disk handle or a path with a drive, a path on
 *    that disk (a HostFS disk: the host path of its host file); a bare
 *    name is looked for on the host's PATH, then in the working
 *    directory.  The empty string runs the host's command interpreter
 *    with the arguments as its command line.  What the host can run is
 *    the host's: a DOS program on dos32 (INT 21h EXEC), a program of
 *    the host's format on Linux (a DOS program needs an emulator that
 *    the PATH finds), a .BAT file through the command interpreter on
 *    dos32.
 *  - The working directory: a path on a disk, or (both 0) where GEOS
 *    was started.
 *  - The arguments are a DOS command tail: at most 126 characters
 *    (ERROR_ARGS_TOO_LONG), words separated by blanks.
 *  - DEF_INTERACTIVE gives the program the console of GEOS (else it has
 *    none); DEF_PROMPT and DEF_FORCED_SHUTDOWN have nothing to do: GEOS
 *    keeps all its state and waits.
 *  - The result is 0 when the program ran, whatever its exit status
 *    (as in DOS the status was lost with the restart); ERROR_FILE_NOT_FOUND
 *    if it could not be found or started, ERROR_DOS_EXEC_IN_PROGRESS
 *    while another DosExec runs, ERROR_ARGS_TOO_LONG.
 */
#include "kernelC.h"
#include <system.h>
#include <file.h>
#include <Internal/fsDriver.h>
#include "ghal.h"
#include "hostfs.h"

#include <string.h>

#define DOSEXEC_TAIL_MAX	126
#define DOSEXEC_HPATH		512

static Boolean execBusy;

/* the host path of `path' on `disk' (0: the current path); the error
 * if there is none */
static word HostPathOf(DiskHandle disk, const char *path, char *out,
		       size_t size)
{
    char dp[FILE_DISK_PATH_SIZE];
    FSDDisk *d = FileResolveOn(disk, path, dp, sizeof(dp));

    if (!d)
	return ThreadGetError() ? ThreadGetError() : ERROR_PATH_NOT_FOUND;
    if (FSD_OF(d) != &hostFSDriver)
	return ERROR_PATH_NOT_FOUND;
    return HostFSHostPath(d, dp, out, size);
}

static Boolean IsFile(const char *host)
{
    ghal_fs_info info;

    return ghal_fs_stat(host, &info) == GHAL_OK &&
	   !(info.attrs & GHAL_FS_ATTR_DIR);
}

static word Run(const char *prog, DiskHandle progDisk, const char *arguments,
		const char *execDir, DiskHandle execDisk, DosExecFlags flags)
{
    char host[DOSEXEC_HPATH], cwdBuf[DOSEXEC_HPATH];
    const char *cwd = NULL;
    unsigned gf = (flags & DEF_INTERACTIVE) ? GHAL_EXEC_INTERACTIVE : 0;
    ghal_status s;
    word e;
    int status;

    if (!arguments)
	arguments = "";
    if (strlen(arguments) > DOSEXEC_TAIL_MAX)
	return ERROR_ARGS_TOO_LONG;
    if (execDisk || (execDir && execDir[0])) {
	e = HostPathOf(execDisk, execDir ? execDir : "", cwdBuf,
		       sizeof(cwdBuf));
	if (e)
	    return e;
	{
	    ghal_fs_info info;

	    if (ghal_fs_stat(cwdBuf, &info) != GHAL_OK ||
		!(info.attrs & GHAL_FS_ATTR_DIR))
		return ERROR_PATH_NOT_FOUND;
	}
	cwd = cwdBuf;
    }
    if (!prog || !prog[0]) {
	gf |= GHAL_EXEC_COMMAND;
	host[0] = 0;
    } else if (!progDisk && !strpbrk(prog, "\\/:")) {
	/* a name: the host's PATH, as a last resort the working directory */
	char hname[HOSTFS_NAME_MAX];

	if (ghal_exec_search(prog, host, sizeof(host)) != GHAL_OK) {
	    if (!cwd || HostFSLookup(cwd, prog, hname, sizeof(hname)) !=
								GHAL_OK ||
		!HostFSJoin(host, sizeof(host), cwd, hname) || !IsFile(host))
		return ERROR_FILE_NOT_FOUND;
	}
    } else {
	e = HostPathOf(progDisk, prog, host, sizeof(host));
	if (e)
	    return e == ERROR_PATH_NOT_FOUND ? ERROR_FILE_NOT_FOUND : e;
	if (!IsFile(host))
	    return ERROR_FILE_NOT_FOUND;
    }
    s = ghal_exec(host, arguments, cwd, gf, &status);
    switch (s) {
    case GHAL_OK:
	return 0;
    case GHAL_ERR_NOMEM:
	return ERROR_INSUFFICIENT_MEMORY;
    case GHAL_ERR_INVAL:
	return ERROR_ARGS_TOO_LONG;
    case GHAL_ERR_UNSUPPORTED:
	return ERROR_UNSUPPORTED_FUNCTION;
    default:
	return ERROR_FILE_NOT_FOUND;
    }
}

word _cdecl
DosExec(const char *prog, DiskHandle progDisk, const char *arguments,
	const char *execDir, DiskHandle execDisk, DosExecFlags flags)
{
    Boolean busy;
    word e;

    ghal_crit_enter();
    busy = execBusy;
    execBusy = TRUE;
    ghal_crit_leave();
    if (busy) {
	ThreadSetError(ERROR_DOS_EXEC_IN_PROGRESS);
	return ERROR_DOS_EXEC_IN_PROGRESS;
    }
    e = Run(prog, progDisk, arguments, execDir, execDisk, flags);
    execBusy = FALSE;
    if (e)
	ThreadSetError(e);
    return e;
}
