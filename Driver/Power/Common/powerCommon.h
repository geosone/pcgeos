/*
 * powerCommon.h -- what the common power driver code (Driver/Power/Common:
 * powerCode.c, powerBattery.c, powerUtils.goc, beside the asm files of
 * the same names) shares with the drivers that are built on it (NoPower,
 * APM).  The asm configured it with assembly flags in powerGeode.def
 * (POLL_BATTERY, DISPLAY_MESSAGES, PCMCIA_SUPPORT); in C the driver hands
 * PowerInit a PowerCommonConfig and supplies the two routines below.
 *
 * Not ported: PCMCIA_SUPPORT.  PowerInit loaded pcmcia.geo (noload) and
 * PowerDeviceOnOff passed PDT_PCMCIA_SOCKET to PCMCIADeviceOnOff; there
 * is no PCMCIA library in the port (Library/ has none), so the socket
 * calls are taken and ignored, as the asm did when the library was not
 * there.
 */
#ifndef POWERCOMMON_H
#define POWERCOMMON_H

#include <geos.h>
#include <geosdriver.h>
#include <Internal/powerDr.h>

typedef struct {
    /* the battery poll (POLL_BATTERY): the routine (BatteryPoll, or
     * the driver's own; NULL: no poll), ticks to the first poll, ticks
     * between polls */
    void	(*PCC_pollRoutine)(word data, dword tickCount);
    word	PCC_pollInitialWait;
    word	PCC_pollInterval;
    /* NUMBER_OF_CUSTOM_POWER_WARNINGS */
    word	PCC_numCustomWarnings;
} PowerCommonConfig;

/* supplied by the driver: its strategy (PowerStrategy of the asm) and
 * the strings of its StringsUI resource by index: the warnings first
 * (MainWarningString + i, i < NUMBER_OF_STANDARD_POWER_WARNINGS +
 * PCC_numCustomWarnings, in the order of the PowerWarnings bits from the
 * top), then the driver's own */
extern Boolean PowerStrategy(word function, DriverRegs *r);
extern optr    PowerString(word index);

/* powerCode.c */
extern void PowerInit(const PowerCommonConfig *config);
extern void PowerExit(void);
extern void PowerDeviceOnOff(DriverRegs *r);

/* powerBattery.c: DR_POWER_GET_STATUS with t; a dialog in the UI for
 * each new warning */
extern void GenerateWarnings(PowerGetStatusType t);
/* the poll routine of POLL_BATTERY: GenerateWarnings(PGST_POLL_WARNINGS)
 * (interrupt context) */
extern void BatteryPoll(word data, dword tickCount);

/*
 * powerUtils.goc.  CallRoutineInUI: routine(ax, bx, cx, dx, si, di) in
 * the UI thread (MSG_PROCESS_CALL_ROUTINE, force queue).  Its words are
 * all a routine gets: handles do not fit (Port32), strings go by index.
 * DisplayMessage (in the UI thread): the dialog of string index (ax
 * CustomDialogBoxFlags, si the index); TRUE if not shown because the
 * last one is still up.  As a routine of CallRoutineInUI:
 * DisplayMessageRoutine.
 */
typedef void PowerUIRoutine(word ax, word bx, word cx, word dx, word si,
			    word di);
extern void    CallRoutineInUI(PowerUIRoutine *routine, word ax, word bx,
			       word cx, word dx, word si);
extern Boolean DisplayMessage(word flags, word index);
extern void    DisplayMessageRoutine(word ax, word bx, word cx, word dx,
				     word si, word di);
/* MSG_USER_PROMPT_FOR_PASSWORD to the UI process (force queue) */
extern void    PowerPromptForPassword(void);
/* the response queue of the dialogs; freed at the driver's exit */
extern void    PowerFreeMessageQueue(void);

#endif /* POWERCOMMON_H */
