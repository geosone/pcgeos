/*
 * powerBattery.c -- the battery poll of the power drivers
 * (powerBattery.asm): a routine timer asks the driver for warnings
 * (DR_POWER_GET_STATUS, PGST_POLL_WARNINGS) and has the UI thread put
 * up a dialog for each one.
 */
#include "powerCommon.h"
#include <uDialog.h>
#include <string.h>

/* the driver's NUMBER_OF_CUSTOM_POWER_WARNINGS (powerCode.c) */
extern word powerNumCustomWarnings;

/* ConveyWarning: a warning dialog for each bit of ax, from the top (in
 * the UI thread) */
static void ConveyWarning(word ax, word bx, word cx, word dx, word si,
			  word di)
{
    word i, n = NUMBER_OF_STANDARD_POWER_WARNINGS + powerNumCustomWarnings;

    (void) bx; (void) cx; (void) dx; (void) si; (void) di;
    for (i = 0; i < n && i < 16; i++, ax <<= 1)
	if (ax & 0x8000)
	    (void) DisplayMessage(CDBF_SYSTEM_MODAL |
				  (CDT_WARNING << CDBF_DIALOG_TYPE_OFFSET) |
				  (GIT_NOTIFICATION <<
				   CDBF_INTERACTION_TYPE_OFFSET), i);
}

/* GenerateWarnings: the warnings of t, if any, to the UI */
void GenerateWarnings(PowerGetStatusType t)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = t;
    if (PowerStrategy(DR_POWER_GET_STATUS, &r))
	return;			/* EC: FUNCTION_MUST_BE_SUPPORTED */
    if ((word) r.DR_ax)
	CallRoutineInUI(ConveyWarning, (word) r.DR_ax, 0, 0, 0, 0);
}

/* BatteryPoll: the poll timer (interrupt context, as in the asm) */
void BatteryPoll(word data, dword tickCount)
{
    (void) data;
    (void) tickCount;
    GenerateWarnings(PGST_POLL_WARNINGS);
}
