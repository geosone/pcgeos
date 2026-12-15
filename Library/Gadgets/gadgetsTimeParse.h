/*
 * gadgetsTimeParse.h -- the time input parser (uiTimeInputParse.goc): the
 * states to start in, as the numbers of their first rows in the table of
 * transitions, and the parse routine.
 */
#ifndef _GADGETS_TIMEPARSE_H_
#define _GADGETS_TIMEPARSE_H_

typedef word TimeParseState;

/* (the rows each state has, with its end mark, add up to the next one) */
#define TPS_tmEmpty		0
#define TPS_tm0To1		(TPS_tmEmpty + 4)
#define TPS_tm2			(TPS_tm0To1 + 4)
#define TPS_tm2Chars		(TPS_tm2 + 6)
#define TPS_tmSep		(TPS_tm2Chars + 5)
#define TPS_tm3Chars		(TPS_tmSep + 4)
#define TPS_tm4Chars		(TPS_tm3Chars + 3)
#define TPS_tmNeedM		(TPS_tm4Chars + 2)
#define TPS_tmAPComplete	(TPS_tmNeedM + 2)
#define TPS_tmrStart		(TPS_tmAPComplete + 2)
#define TPS_iStart		(TPS_tmrStart + 5)
#define TPS_iSep		(TPS_iStart + 3)
#define TPS_oStart		(TPS_iSep + 2)
#define TPS_oValStart		(TPS_oStart + 1)
#define TPS_o0To1		(TPS_oValStart + 4)
#define TPS_o2			(TPS_o0To1 + 3)
#define TPS_o2Chars		(TPS_o2 + 5)
#define TPS_oSep		(TPS_o2Chars + 4)
#define TPS_o3Chars		(TPS_oSep + 3)
#define TPS_oComplete		(TPS_o3Chars + 1)

/* TRUE if the string is no good */
extern Boolean TimeInputParseString(char *dest, const char *src,
				    TimeInputType timeType, byte ampmMode,
				    TimeParseState start);
#endif
