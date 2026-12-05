/*
 * mathGlobals.h -- after mathGlobals.def: the library's routines and
 * variables that are global but not in CInclude/math.h.  Geode build.
 */
#ifndef H_MATHGLOBALS
#define H_MATHGLOBALS

#include <geos.h>
#include <math.h>
#include <localize.h>

/* Float/floatVariable.c */
extern word stackHanOffset;         /* thread-private words of the handle */
/* the tables of the date numbers (segment FloatDateTime) */
extern const byte monthLengths[13];
extern const word daysRunningTotal[12];
extern const word daysRunningTotalLeap[12];
extern const dword decadeDateNum[20];
/* localize.def's DTF_END_DATE_FORMATS, DTF_END_TIME_FORMATS */
#define DTF_START_TIME_FORMATS DTF_HMS
#define NUM_DATE_FORMATS (DTF_HMS - DTF_LONG)
#define NUM_TIME_FORMATS (DTF_HM_24HOUR + 1 - DTF_HMS)
extern const DateTimeFormat stringGetDateNumberLookup[NUM_DATE_FORMATS];
extern const DateTimeFormat stringGetTimeNumberLookup[NUM_TIME_FORMATS];

/* the pre-defined formats (idata: localized at LCT_ATTACH), by byte
 * offset: a FormatIdType less FORMAT_ID_PREDEF; and their names'
 * strings (resource FloatFormatStrings, Float/floatVariable.goc) */
#define NUM_FORMAT_PARAMS 33
extern FormatParams FormatPreDefTbl[NUM_FORMAT_PARAMS];
extern optr FloatFormatGetPreDefName(word i);

/* UI/uiFormatGlobal.goc (CInclude/math.goh, for the .c files) */
extern void _pascal FloatFormatGetFormatParamsWithToken(
                                    FormatInfoStruc *formatInfoStruc,
                                    FormatParams *buffer);

/* Main/mainMain.goc */
extern void FloatFormatInitFormatNames(void);
extern void FloatFormatLocalizeFormats(void);

/* Float/floatDateTime.c */
extern Boolean FloatFloatToDateTime(FFA_stackFrame *frame, char *resultString,
                                    FloatNum *number, word *numChars);

/* Float/floatFloatToAscii.c */
extern void FloatCopyErrorStr(char *dest);

/* Float/floatStack.c */
extern void _pascal FloatSetStackSize(word size);

/* Float/floatFixed.c */
extern sword _pascal FloatCompPtr(FloatNum *dssi, FloatNum *esdi);

/* Float/floatLow.c */
extern word _pascal FloatFSTSW(void);

#endif /* H_MATHGLOBALS */
