/*
 * gadgetsCommon.h -- the routines of uiCommon.asm that the other files of
 * the Interface Gadgets library share.  The asm ones took their arguments
 * in registers and the object in *ds:si; these take the optr, the date or
 * time structure and the values.
 */
#ifndef _GADGETS_COMMON_H_
#define _GADGETS_COMMON_H_


/* controller children */
extern MemHandle GetChildBlock(optr self);
extern word GetChildBlockAndFeatures(optr self, MemHandle *block);
/* msg to the object (the chunk) in the controller's child block, MF_CALL;
 * NULL if there is no child block */
extern void *ObjCallControlChild(optr self, ChunkHandle child, Message msg,
				 const void *params, dword paramSize,
				 void *reply, dword replySize);

/* the date structure */
extern void SetDate(DateStruct *d, word year, byte month, byte day,
		    byte weekday);
extern void GetDate(const DateStruct *d, word *year, byte *month, byte *day,
		    byte *weekday);

/* strings: count 0 = to the NULL of the source, which is copied/added too */
extern void StrCopy(char *dest, const char *src, word count);
extern void StrCat(char *dest, const char *src, word count);

extern char GetSystemTimeSeparator(void);
extern char GetSystemDateSeparator(void);
extern void AddSelfToDateTimeGCNLists(optr self);
extern void RemoveSelfFromDateTimeGCNLists(optr self);

/* msg with its parameters to the controller's output, after making the
 * controller's parent applyable */
extern void GadgetOutputActionRegs(optr self, Message msg, const void *params,
				   word paramSize);

/* the strings of the library (resource GadgetsStrings): the chunk's text,
 * the block locked until UnlockStringResource */
extern const char *LockStringResource(ChunkHandle chunk);
extern void UnlockStringResource(void);

/* time: add (subtract) minutes to the time of day; the offset times wrap
 * over -24:00 .. 24:00 as signed hours and minutes */
extern void IncrementTime(TimeStruct *t, byte minutes);
extern void DecrementTime(TimeStruct *t, byte minutes);
extern void IncrementOffsetTime(TimeStruct *t, byte minutes);
extern void DecrementOffsetTime(TimeStruct *t, byte minutes);

/* dates; the day of the week goes with the day */
extern void DecrementDate(DateStruct *d);
extern void IncrementDate(DateStruct *d);
extern void IncrementWeek(DateStruct *d);
extern void DecrementWeek(DateStruct *d);
extern void IncrementMonth(DateStruct *d);
extern void DecrementMonth(DateStruct *d);
extern void IncrementYear(DateStruct *d);
extern void DecrementYear(DateStruct *d);
/* the number of the week of the date (1 ..) */
extern word GetWeekNumber(word year, byte month, byte day);

/*
 * Keyboard maps (uiManager.asm's KeyAction, uiTimeInputText.asm's KeyToMsg).
 * A KeyAction is taken for a key if the character matches and, with no
 * handler, neither a shift state nor a (sticky) toggle state is set; with
 * a handler, if the handler says (FALSE: this is it).
 */
typedef struct _KeyAction KeyAction;
typedef Boolean KeyActionHandler(byte toggleState, byte shiftState);
struct _KeyAction {
    word		KA_char;
    KeyActionHandler	*KA_handler;
    word		KA_msg;
};
#define TS_NONE		0
#define SS_NONE		0
#define SS_ANYSHIFT	(SS_LSHIFT | SS_RSHIFT)
#define SS_ANYCTRL	(SS_LCTRL | SS_RCTRL)

/* TRUE and the message of the key in the map, FALSE if it is not there */
extern Boolean KeyToMsg(const KeyAction *map, word numActions, word character,
			byte shiftState, byte toggleState, word *msg);
extern Boolean KeyFuncStick(byte toggleState, byte shiftState);
extern const KeyAction ditKeymap[3];
extern const KeyAction dsKeymap[4];

#endif
