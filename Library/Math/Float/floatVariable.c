/*
 * floatVariable.c -- after floatVariable.def: the variables of the float
 * module.
 */
#include "fpstack.h"
#include "../mathGlobals.h"

/* offset of the thread-private words of the stack handle (MathLibraryEntry) */
word stackHanOffset;

/* ---- segment FloatDateTime: the tables of the date numbers ---- */

const byte monthLengths[13] = {
    0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

/* the days before the first of a month */
const word daysRunningTotal[12] = {
    0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
};
const word daysRunningTotalLeap[12] = {
    0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335
};

/* the date number of Jan 1 of 1900, 1910, ... 2090 */
const dword decadeDateNum[20] = {
    1, 3653, 7305, 10958, 14610, 18263, 21915, 25568, 29220, 32873,
    36525, 40178, 43830, 47483, 51135, 54788, 58440, 62093, 65745, 69398
};

/* FloatStringGetDateNumber tries these, in descending order of
 * "complexity" */
const DateTimeFormat stringGetDateNumberLookup[NUM_DATE_FORMATS] = {
    DTF_LONG, DTF_LONG_CONDENSED, DTF_LONG_NO_WEEKDAY,
    DTF_LONG_NO_WEEKDAY_CONDENSED, DTF_MY_LONG, DTF_MD_LONG,
    DTF_MD_LONG_NO_WEEKDAY, DTF_SHORT, DTF_ZERO_PADDED_SHORT, DTF_MD_SHORT,
    DTF_MY_SHORT, DTF_YEAR, DTF_MONTH, DTF_DAY, DTF_WEEKDAY
};

const DateTimeFormat stringGetTimeNumberLookup[NUM_TIME_FORMATS] = {
    DTF_HMS, DTF_HMS_24HOUR, DTF_HM, DTF_HM_24HOUR, DTF_H, DTF_MS
};
