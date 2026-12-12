/*
 * apmRegister.c -- the on/off routines of the APM power drivers
 * (apmRegister.asm): up to APM_MAX_CALL_BACKS routines are called with
 * the PowerNotifyChange when the machine suspends and resumes.  A
 * routine that goes is replaced by the last one.
 *
 * Difference from the asm: it took an eleventh routine (ja instead of
 * jae) into a table of ten; here the eleventh is refused.
 */
#include "apm.h"

static byte numCallbackRoutines;
static PowerNotifyRoutine *callbackTable[APM_MAX_CALL_BACKS];

Boolean APMRegisterPowerOnOffNotify(PowerNotifyRoutine *fn)
{
    Boolean full;

    ghal_crit_enter();			/* INT_OFF */
    full = numCallbackRoutines >= APM_MAX_CALL_BACKS;
    if (!full)
	callbackTable[numCallbackRoutines++] = fn;
    ghal_crit_leave();
    return full;
}

void APMCallPowerNotifyCallbacks(PowerNotifyChange change)
{
    word i;

    for (i = 0; i < numCallbackRoutines; i++)
	callbackTable[i](change);
}

Boolean APMOnOffUnregister(PowerNotifyRoutine *fn)
{
    word i;
    Boolean notFound = TRUE;

    ghal_crit_enter();
    for (i = 0; i < numCallbackRoutines; i++)
	if (callbackTable[i] == fn) {
	    callbackTable[i] = callbackTable[--numCallbackRoutines];
	    notFound = FALSE;
	    break;
	}
    ghal_crit_leave();
    return notFound;
}
