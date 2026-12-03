/*
 * sysMisc.c -- SysShutdown (after SysShutdown of sysMisc.asm and
 * _SysShutdown of sysC.asm).
 *
 *	SysShutdown(SST_CLEAN, optr ackOD, Message ackMsg)
 *	SysShutdown(SST_SUSPEND, optr ackOD, Message ackMsg)
 *	SysShutdown(SST_CLEAN_REBOOT, optr ackOD, Message ackMsg)
 *	SysShutdown(SST_POWER_OFF, optr ackOD, Message ackMsg)
 *	SysShutdown(SST_DIRTY, const char *reason)	(NULL: no reason)
 *	SysShutdown(SST_FINAL, const char *reason)
 *	SysShutdown(SST_CONFIRM_END, Boolean allowShutdown)
 *	SysShutdown(SST_CLEAN_FORCED / SST_PANIC / SST_REBOOT / SST_RESTART /
 *		    SST_CONFIRM_START)
 *
 * A clean shutdown or suspend asks the objects on the system GCN list
 * GCNSLT_SHUTDOWN_CONTROL with MSG_META_CONFIRM_SHUTDOWN(confirmed,
 * type).  Each answers with SST_CONFIRM_START (which gives it the right
 * to ask the user, one at a time; TRUE if someone refused already) and
 * SST_CONFIRM_END (FALSE refuses).  When the last answer is in, ackOD
 * gets ackMsg with { word confirmed }; without an ackOD the UI gets
 * MSG_META_DETACH if all agreed.  Only one clean shutdown or suspend
 * runs at a time: another one returns TRUE.
 *
 * SST_CLEAN_FORCED detaches the UI, which comes back with SST_FINAL;
 * without a UI it ends at once.  SST_DIRTY, SST_FINAL, SST_PANIC and
 * SST_REBOOT end GEOS (EndGeos, bootBoot.c): they return only to the boot
 * thread.
 *
 * SST_RESTART returns TRUE: the C kernel cannot reload itself (DOS16
 * returned the same when loader.exe could not be found).  Not yet: the
 * task driver (EF_RUN_DOS).
 *
 * Also here: SysSetExitFlags, SysGet/SetECLevel, SysGetDosEnvironment
 * (the host's environment), the pen routines (no digitizer yet),
 * UtilHex32ToAscii and UtilAsciiToHex32.
 */
#include "kernelC.h"
#include "sysVariable.h"
#include "ghal.h"
#include <system.h>
#include <ec.h>
#include <localize.h>

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "../IM/imInt.h"
#include <input.h>
#include <timer.h>
#include <Internal/videoDr.h>
#include <Internal/powerDr.h>
#include <geosdriver.h>

#define SST_POWER_OFF_TYPE	(SST_CLEAN_REBOOT + 1)	/* system.def */
#define KMSG_META_CONFIRM_SHUTDOWN	702		/* gcnlist.goh */
#define GCNSLT_SHUTDOWN_CONTROL_LIST	14
#define GCNSCT_SUSPEND_TYPE	0
#define GCNSCT_SHUTDOWN_TYPE	1

typedef struct {
    word	confirmed;
    int		type;		/* GCNShutdownControlType */
} ConfirmShutdownParams;

typedef struct {
    word	callerID;
    optr	ackOD;
} DetachParams;

static void SendAck(Boolean ok)
{
    word confirmed = ok;
    DetachParams dp;

    if (OptrToHandle(shutdownAckOD)) {
	CObjMessageP(0, shutdownAckOD, shutdownAckMsg, &confirmed, sizeof(confirmed), NULL, 0);
	return;
    }
    /* nobody to tell: the UI detaches if all agreed */
    if (ok && kernelUIHandle) {
	dp.callerID = 0;
	dp.ackOD = 0;
	CObjMessageP(0, ConstructOptr(kernelUIHandle, 0), KMSG_META_DETACH,
		     &dp, sizeof(dp), NULL, 0);
    }
}

static Boolean ConfirmEnd(Boolean allow)
{
    Boolean ok;

    if (!allow)
	shutdownOK = FALSE;
    KSemV(&shutdownConfirmSem);
    KSemP(&shutdownBroadcastSem, KSEM_FOREVER);
    if (shutdownConfirmCount && !--shutdownConfirmCount) {
	ok = shutdownOK;
	shutdownOK = TRUE;
	SendAck(ok);
    }
    KSemV(&shutdownBroadcastSem);
    return FALSE;
}

static Boolean CleanOrSuspend(int gcnType, optr od, Message msg)
{
    ConfirmShutdownParams p;
    EventHandle ev;
    word n;

    KSemP(&shutdownBroadcastSem, KSEM_FOREVER);
    if (shutdownConfirmCount) {
	KSemV(&shutdownBroadcastSem);
	return TRUE;
    }
    shutdownAckOD = od;
    shutdownAckMsg = msg;
    /* 1, plus 10000 against answers that come in before the count of the
     * list is known */
    shutdownConfirmCount = 10001;
    KSemV(&shutdownBroadcastSem);

    p.confirmed = 0;
    p.type = gcnType;
    CObjMessageP(MF_RECORD, 0, KMSG_META_CONFIRM_SHUTDOWN, &p, sizeof(p),
		 &ev, sizeof(ev));
    n = GCNListSend(MANUFACTURER_ID_GEOWORKS, GCNSLT_SHUTDOWN_CONTROL_LIST,
		    ev, 0, 0);
    KSemP(&shutdownBroadcastSem, KSEM_FOREVER);
    shutdownConfirmCount = shutdownConfirmCount + n - 10000;
    KSemV(&shutdownBroadcastSem);
    /* our own answer: we allow it */
    KSemP(&shutdownConfirmSem, KSEM_FOREVER);
    return ConfirmEnd(TRUE);
}

Boolean SysShutdown(SysShutdownType type, ...)
{
    va_list ap;
    optr od = 0;
    Message msg = 0;
    const char *reason = NULL;
    Boolean allow = TRUE;
    DetachParams dp;

    va_start(ap, type);
    switch ((int) type) {
    case SST_CLEAN:
    case SST_SUSPEND:
    case SST_CLEAN_REBOOT:
    case SST_POWER_OFF_TYPE:
	od = va_arg(ap, optr);
	msg = (Message) va_arg(ap, unsigned int);
	break;
    case SST_DIRTY:
    case SST_FINAL:
	reason = va_arg(ap, const char *);
	break;
    case SST_CONFIRM_END:
	allow = (Boolean) va_arg(ap, int);
	break;
    default:
	break;
    }
    va_end(ap);

    switch ((int) type) {
    case SST_DIRTY:
	EndGeos(KEF_DIRTY, reason);
	return FALSE;
    case SST_FINAL:
	EndGeos(0, reason);
	return FALSE;
    case SST_PANIC:
	EndGeos(KEF_DIRTY, NULL);
	return FALSE;
    case SST_REBOOT:
	EndGeos(KEF_RESET, NULL);
	return FALSE;
    case SST_RESTART:
	return TRUE;
    case SST_CLEAN_FORCED:
	if (!kernelUIHandle) {
	    EndGeos(0, NULL);
	    return FALSE;
	}
	dp.callerID = 0;
	dp.ackOD = 0;
	CObjMessageP(0, ConstructOptr(kernelUIHandle, 0), KMSG_META_DETACH,
		     &dp, sizeof(dp), NULL, 0);
	return FALSE;
    case SST_POWER_OFF_TYPE:
	kernelExitFlags |= KEF_POWER_OFF;
	return CleanOrSuspend(GCNSCT_SHUTDOWN_TYPE, od, msg);
    case SST_CLEAN_REBOOT:
	kernelExitFlags |= KEF_RESET;
	return CleanOrSuspend(GCNSCT_SHUTDOWN_TYPE, od, msg);
    case SST_CLEAN:
	return CleanOrSuspend(GCNSCT_SHUTDOWN_TYPE, od, msg);
    case SST_SUSPEND:
	return CleanOrSuspend(GCNSCT_SUSPEND_TYPE, od, msg);
    case SST_CONFIRM_START:
	KSemP(&shutdownConfirmSem, KSEM_FOREVER);
	if (shutdownOK)
	    return FALSE;
	ConfirmEnd(FALSE);
	return TRUE;
    case SST_CONFIRM_END:
	return ConfirmEnd(allow);
    default:
	KernelFatal(BAD_SHUTDOWN_TYPE);
	return TRUE;
    }
}

dword SysGetConfig(void)
{
    return (dword) sysConfig | ((dword) SPT_80486 << 16) |
	   ((dword) SMT_UNKNOWN << 24);
}

/* ---------------------------------------------------------------------
 * Exit flags, error-check level, DOS environment, pen (sysMisc.asm)
 * ------------------------------------------------------------------- */

/* the bits of system.h (it has no EF_POWER_OFF) */
#define EXIT_FLAGS_MASK	(EF_PANIC | EF_RUN_DOS | EF_OLD_EXIT | EF_RESET | \
			 EF_RESTART)

word SysSetExitFlags(ExitFlags bitsToSet, ExitFlags bitsToClear)
{
    EC_CHECK(!(bitsToSet & ~EXIT_FLAGS_MASK) &&
	     !(bitsToClear & ~EXIT_FLAGS_MASK), BAD_EXIT_FLAGS);
    ghal_crit_enter();
    exitFlags = (ExitFlags) ((exitFlags | bitsToSet) &
				      ~bitsToClear);
    ghal_crit_leave();
    return exitFlags;
}

ErrorCheckingFlags SysGetECLevel(MemHandle *checksumBlock)
{
    if (checksumBlock)
	*checksumBlock = sysECBlock;
    return sysECLevel;
}

/* kept for SysGetECLevel; the C kernel's checks do not depend on it */
void SysSetECLevel(ErrorCheckingFlags flags, MemHandle checksumBlock)
{
    sysECLevel = flags;
    sysECBlock = checksumBlock;
}

/* the variable from the host's environment (the asm read the DOS
 * environment block of the loader); TRUE if there is none */
Boolean SysGetDosEnvironment(const char *variable, char *buffer, word bufSize)
{
    const char *v;
    size_t n;

    if (!variable || !*variable || !bufSize || !(v = getenv(variable)))
	return TRUE;
    n = strlen(v);
    if (n >= bufSize)
	n = bufSize - 1;
    memcpy(buffer, v, n);
    buffer[n] = 0;
    return FALSE;
}

/* no pen digitizer yet: not in pen mode, the default ink size of
 * sysMisc.asm (inkDefaultWidthAndHeight, 2 x 2) */
/* [system] penBased; the brush of ink (bootVariable.c) */
Boolean SysGetPenMode(void)
{
    return penBoolean;
}

word SysGetInkWidthAndHeight(void)
{
    return inkDefaultWidthAndHeight;
}

void SysSetInkWidthAndHeight(word widthAndHeight)
{
    inkDefaultWidthAndHeight = widthAndHeight;
}

/* ---------------------------------------------------------------------
 * UtilHex32ToAscii, UtilAsciiToHex32 (sysMisc.asm)
 * ------------------------------------------------------------------- */

word UtilHex32ToAscii(char *buffer, dword value, UtilHexToAsciiFlags flags)
{
    char digits[10];
    char sep = 0;
    word n = 0, len = 0, i;

    if ((flags & UHTAF_SIGNED_VALUE) && (sdword) value < 0) {
	value = (dword) -(sdword) value;	/* 0x80000000 stays itself */
	buffer[len++] = '-';
    }
    do {
	digits[n++] = (char) ('0' + value % 10);
	value /= 10;
    } while (value);
    if (flags & UHTAF_INCLUDE_LEADING_ZEROS)
	while (n < 10)
	    digits[n++] = '0';
    if (flags & UHTAF_THOUSANDS_SEPARATORS) {
	LocalNumericFormat lnf;
	LocalGetNumericFormat(&lnf);
	sep = (char) lnf.thousandsSeparator;
    }
    for (i = n; i; i--) {
	buffer[len++] = digits[i - 1];
	if (sep && (i == 10 || i == 7 || i == 4))
	    buffer[len++] = sep;
    }
    if (flags & UHTAF_NULL_TERMINATE)
	buffer[len] = 0;
    return len;
}

/* FALSE if the string is a number (in *value); else TRUE and *value is
 * the UtilAsciiToHexError */
Boolean UtilAsciiToHex32(const char *string, sdword *value)
{
    dword v = 0;
    Boolean neg = FALSE;

    if (*string == '+')
	string++;
    else if (*string == '-') {
	neg = TRUE;
	string++;
    }
    for (; *string; string++) {
	unsigned d = (unsigned char) *string - '0';
	if (d > 9) {
	    *value = UATH_NON_NUMERIC_DIGIT_IN_STRING;
	    return TRUE;
	}
	if (v > (0xffffffffUL - d) / 10) {
	    *value = UATH_CONVERT_OVERFLOW;
	    return TRUE;
	}
	v = v * 10 + d;
    }
    if (neg) {
	if (v & 0x80000000UL) {
	    *value = UATH_CONVERT_OVERFLOW;
	    return TRUE;
	}
	v = (dword) -(sdword) v;
    }
    *value = (sdword) v;
    return FALSE;
}

void SysDisableAPO(void)
{
    ghal_crit_enter();
    im.disableAPOCount++;
    ghal_crit_leave();
    if (!im.disableAPOCount)
	KernelFatal(DISABLE_APO_COUNT_OVERFLOW);
}

void SysEnableAPO(void)
{
    ghal_crit_enter();
    if (!im.disableAPOCount) {
	ghal_crit_leave();
	KernelFatal(DISABLE_APO_COUNT_OVERFLOW);
    }
    im.disableAPOCount--;
    ghal_crit_leave();
}
