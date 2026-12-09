/*
 * sysInit.c -- the command tail of sysInit.asm (SysCheckArg and the
 * switches InitSys reads), and the scans of the loader's switches
 * (GetIniKey of Loader/ini.asm, ParseCmdLineStdPaths of
 * Loader/path.asm), which the C kernel does itself: Loader/main.c hands
 * the tail to KernelBoot as the DOS16 loader left it in the PSP.
 *
 * The switches:
 *   /p<suffix>    the key of [paths] that names the further init files
 *                 is "ini<suffix>" (Initfile/initfileHigh.c)
 *   /sp_<key>:<dir>  a directory of a standard path before those of
 *                 [paths] (<key> as in [paths]: "document",
 *                 "userdatafont", ...; File/filePath.c)
 *   /s            SCF_UNDER_SWAT
 *   /r            SCF_RESTARTED (GEOS restarted after a task switch)
 *   /log          SCF_LOGGING
 * The memory switches of the DOS16 loader and kernel (/m<nnn>,
 * /mr<nnn>, /nomem) have no meaning on a host, which gives the memory;
 * they are skipped as all switches are (ProcessCommandLine).
 */
#include "kernelC.h"

#include <system.h>
#include <string.h>

#define SYS_TAIL_SIZE 256

static char cmdTail[SYS_TAIL_SIZE];

void SysSetCommandTail(const char *tail)
{
    cmdTail[0] = 0;
    if (tail) {
	strncpy(cmdTail, tail, sizeof(cmdTail) - 1);
	cmdTail[sizeof(cmdTail) - 1] = 0;
    }
}

static Boolean IsArgEnd(char c)
{
    return c == 0 || c == ' ' || c == '\t' || c == '\r';
}

Boolean SysCheckArg(const char *arg)
{
    const char *p = cmdTail;
    size_t n = strlen(arg);

    while ((p = strchr(p, '/')) != NULL) {
	p++;
	/* an exact match: the switch ends there, or another starts */
	if (!strncmp(p, arg, n) && (IsArgEnd(p[n]) || p[n] == '/'))
	    return TRUE;
    }
    return FALSE;
}

static char Lower(char c)
{
    return (char) (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
}

Boolean SysFindArgPrefix(const char *prefix, word nth, char *buf,
			 word size)
{
    const char *p = cmdTail;
    size_t n = strlen(prefix), i;
    word j;

    while ((p = strchr(p, '/')) != NULL) {
	p++;
	for (i = 0; i < n && Lower(p[i]) == prefix[i]; i++)
	    ;
	if (i < n)
	    continue;
	if (nth--)
	    continue;
	p += n;
	for (j = 0; !IsArgEnd(p[j]) && j + 1 < size; j++)
	    buf[j] = p[j];
	buf[j] = 0;
	return TRUE;
    }
    return FALSE;
}

void SysInitArgs(void)
{
    if (SysCheckArg("s"))
	sysConfig |= SCF_UNDER_SWAT;
    if (SysCheckArg("log"))
	sysConfig |= SCF_LOGGING;
    if (SysCheckArg("r"))
	sysConfig |= SCF_RESTARTED;
}
