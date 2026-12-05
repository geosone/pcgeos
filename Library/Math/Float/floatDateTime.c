/*
 * floatDateTime.c -- after floatDateTime.asm: the date and time numbers.
 *
 * A date number counts the days from Jan 1, 1900 (1) to Dec 31, 2099
 * (73049); a time number is the fraction of a day (seconds / 86400).
 * Both live on the float stack, so a spreadsheet can compute with them.
 *
 * The asm had a far routine (FloatGetDateNumber, ...), a C stub
 * (FLOATGETDATENUMBER, ...) and the register routine of the coprocessor
 * libraries (GetDateNumber, ...); here they are the one C routine of
 * CInclude/math.h, exported under each name (math32.gp).  Where the asm
 * returned the carry, the C routine returns FLOAT_GEN_ERR (math.h); the
 * string routines return -1, as their C stubs did.
 */
#include "fpstack.h"
#include <localize.h>
#include <timedate.h>
#include <ec.h>
#include "floatConstant.h"
#include "../mathGlobals.h"

#define NOT_PARSED 0xff         /* LocalParseDateTime: a field not there */

/* IsLeapYear: divisible by 4, and not a century unless by 400 */
static Boolean IsLeapYear(word year)
{
    if (year & 3)
        return FALSE;
    if (year % 100)
        return TRUE;
    return ((year / 100) & 3) == 0;
}

/* GetDaysInMonth */
byte _pascal FloatGetDaysInMonth(word year, byte month)
{
    byte days;

    EC_ERROR_IF(year < YEAR_MIN || year > YEAR_MAX, FLOAT_BAD_ARGUMENT);
    EC_ERROR_IF(month < MONTH_MIN || month > MONTH_MAX, FLOAT_BAD_ARGUMENT);
    days = monthLengths[month];
    if (month == 2 && IsLeapYear(year))
        days++;
    return days;
}

/* CheckDateValid: 1 (carry) if the date is not one; the asm compared
 * signed */
static Boolean CheckDateValid(word year, byte month, byte day)
{
    if ((sword)year < YEAR_MIN || (sword)year > YEAR_MAX)
        return TRUE;
    if ((sbyte)month < MONTH_MIN || (sbyte)month > MONTH_MAX)
        return TRUE;
    if ((sbyte)day < DAY_MIN || (sbyte)day > DAY_MAX)
        return TRUE;
    return (sbyte)day > (sbyte)FloatGetDaysInMonth(year, month);
}

/* GetDaysInYearsSinceYearMin: the days of the years before year, less
 * one leap day per four years (1900 was none) */
static dword GetDaysInYearsSinceYearMin(word year)
{
    word y = (word)(year - YEAR_MIN);
    dword days = (dword)y * YEAR_LENGTH;

    if (y)
        days += (word)(y - 1) >> 2;
    return days;
}

/* GetDateNumber: pushes the date number of a date */
FloatErrorType _pascal FloatGetDateNumber(word year, byte month, byte day)
{
    dword n;

    if (CheckDateValid(year, month, day))
        return FLOAT_GEN_ERR;
    n = GetDaysInYearsSinceYearMin(year) + daysRunningTotal[month - 1];
    if (month > 2 && IsLeapYear(year))
        n++;
    n += day;
    FloatDwordToFloat((sdword)n);
    return 0;
}

/* DateNumberGetYear: pops a date number, returns its year
 * (FLOAT_GEN_ERR if it is none) */
word _pascal FloatDateNumberGetYear(void)
{
    dword n;
    word year;
    sword resid;
    int i;

    FloatTrunc();
    if (FpFloatToDword(&n))
        return FLOAT_GEN_ERR;
    if (n > DATE_NUMBER_MAX || n < DATE_NUMBER_MIN)
        return FLOAT_GEN_ERR;
    for (i = 19; n < decadeDateNum[i]; i--)
        ;
    resid = (sword)(n - decadeDateNum[i]);
    EC_ERROR_IF((n - decadeDateNum[i]) >> 16, FLOAT_BAD_DATE);
    year = (word)(YEAR_MIN + i * 10);
    resid++;
    for (;;) {
        resid = (sword)(resid - YEAR_LENGTH);
        if (IsLeapYear(year))
            resid--;
        if (resid <= 0)
            break;
        year++;
    }
    return year;
}

/* DateNumberGetMonthAndDay: pops a date number; 1 (carry) if it is
 * none */
static Boolean DateNumberGetMonthAndDay(byte *month, byte *day)
{
    const word *totals;
    word year;
    dword n;
    sword days;
    int m;

    FloatDup();
    year = FloatDateNumberGetYear();
    if (year == FLOAT_GEN_ERR) {
        FloatDrop();
        return TRUE;
    }
    totals = IsLeapYear(year) ? daysRunningTotalLeap : daysRunningTotal;
    (void)FpFloatToDword(&n);           /* the number, not truncated */
    n -= GetDaysInYearsSinceYearMin(year);
    EC_ERROR_IF(n >> 16, FLOAT_BAD_DATE);
    EC_ERROR_IF((word)n > YEAR_LENGTH + 1, FLOAT_BAD_DATE);
    days = (sword)n;
    for (m = 11; days <= (sword)totals[m]; m--)
        ;
    days = (sword)(days - totals[m]);
    EC_ERROR_IF(days > DAY_MAX || days < DAY_MIN, FLOAT_BAD_DATE);
    *month = (byte)(m + 1);
    *day = (byte)days;
    return FALSE;
}

/* the C interface: the asm's stub stored bl and bh also after an error
 * (what the registers held); here they are left alone */
void _pascal FloatDateNumberGetMonthAndDay(byte *month, byte *day)
{
    byte m, d;

    if (!DateNumberGetMonthAndDay(&m, &d)) {
        *month = m;
        *day = d;
    }
}

/* DateNumberGetWeekday: ( date -- weekday ), 1 = Sunday ... 7 = Saturday */
void _pascal FloatDateNumberGetWeekday(void)
{
    FloatTrunc();
    FloatWordToFloat(7);
    FloatMod();
    FloatWordToFloat(1);
    FloatAdd();
}

/* CheckTimeValid: the asm compared signed */
static Boolean CheckTimeValid(byte hours, byte minutes, byte seconds)
{
    return (sbyte)hours > HOUR_MAX || (sbyte)minutes > MINUTE_MAX ||
           (sbyte)seconds > SECOND_MAX;
}

/* GetTimeNumber: pushes ((hours * 60 + minutes) * 60 + seconds) / 86400 */
FloatErrorType _pascal FloatGetTimeNumber(byte hours, byte minutes,
                                          byte seconds)
{
    dword s;

    if (CheckTimeValid(hours, minutes, seconds))
        return FLOAT_GEN_ERR;
    s = (word)(hours * 60 + minutes);
    s = s * 60 + seconds;
    FloatDwordToFloat((sdword)s);
    Float86400();
    FloatDivide();
    return 0;
}

/* TimeNumberGetHour: ( time -- hour ), (frac * 86400 + 0.5) DIV 3600 */
void _pascal FloatTimeNumberGetHour(void)
{
    FloatFrac();
    Float86400();
    FloatMultiply();
    FloatPoint5();
    FloatAdd();
    Float3600();
    FloatDIV();
}

/* TimeNumberGetMinutes: ( time -- minutes ), (frac * 86400 MOD 3600)
 * DIV 60 */
void _pascal FloatTimeNumberGetMinutes(void)
{
    FloatFrac();
    Float86400();
    FloatMultiply();
    Float3600();
    FloatMod();
    FloatWordToFloat(60);
    FloatDIV();
}

/* TimeNumberGetSeconds: ( time -- seconds ), frac * 86400 MOD 60 */
void _pascal FloatTimeNumberGetSeconds(void)
{
    FloatFrac();
    Float86400();
    FloatMultiply();
    FloatWordToFloat(60);
    FloatMod();
}

/* what the string routines return for a string that is no date or time
 * (or no valid one): -1, as the asm's C stubs (FLOATSTRINGGETDATENUMBER:
 * the format, or -1 on carry); FLOAT_GEN_ERR would be DTF_LONG_NO_WEEKDAY */
#define STRING_NO_DATE_TIME 0xffff

/* StringGetDateNumber: pushes the date number of a date string, trying
 * the date formats in turn; returns the format that matched, or
 * -1.  A part the format lacks is taken as: the year this
 * year, the month January, the day the first; a weekday alone is the
 * last such day of this month (the asm's arithmetic, see below). */
word _pascal FloatStringGetDateNumber(char *dateString)
{
    TimerDateAndTime t, now;
    word year;
    byte month, day, weekday;
    word fmt = 0;
    int i;

    for (i = 0; i < NUM_DATE_FORMATS; i++) {
        fmt = stringGetDateNumberLookup[i];
        if (LocalParseDateTime(dateString, (DateTimeFormat)fmt, &t))
            break;
    }
    if (i == NUM_DATE_FORMATS)
        return STRING_NO_DATE_TIME;
    year = t.TDAT_year;
    month = (byte)t.TDAT_month;
    day = (byte)t.TDAT_day;
    weekday = (byte)t.TDAT_dayOfWeek;

    if (weekday != NOT_PARSED && year == 0xffff && month == NOT_PARSED &&
        day == NOT_PARSED) {
        /* the days since that weekday, back from today; the asm added a
         * week if that went to the day 0 or before (so it may give a day
         * past the month's end, which is then no date) */
        byte back;
        TimerGetDateAndTime(&now);
        back = (byte)((byte)now.TDAT_dayOfWeek - weekday);
        if ((byte)now.TDAT_dayOfWeek < weekday)
            back = (byte)(back + 7);
        year = now.TDAT_year;
        month = (byte)now.TDAT_month;
        day = (byte)now.TDAT_day;
        if (day > back)
            day = (byte)(day - back);
        else
            day = (byte)(day - back + 7);
    }
    if (year == 0xffff) {
        TimerGetDateAndTime(&now);
        year = now.TDAT_year;
    }
    if (month == NOT_PARSED)
        month = MONTH_MIN;
    if (day == NOT_PARSED)
        day = DAY_MIN;
    if (CheckDateValid(year, month, day))
        return STRING_NO_DATE_TIME;
    if (FloatGetDateNumber(year, month, day))
        return STRING_NO_DATE_TIME;
    return fmt;
}

/* StringGetTimeNumber: pushes the time number of a time string; returns
 * 0 (as the asm's C stub: not the format), or -1.  A part not
 * there is 0. */
word _pascal FloatStringGetTimeNumber(char *timeString)
{
    TimerDateAndTime t;
    byte h, m, s;
    word fmt = 0;
    int i;

    for (i = 0; i < NUM_TIME_FORMATS; i++) {
        fmt = stringGetTimeNumberLookup[i];
        if (LocalParseDateTime(timeString, (DateTimeFormat)fmt, &t))
            break;
    }
    if (i == NUM_TIME_FORMATS)
        return STRING_NO_DATE_TIME;
    h = (byte)t.TDAT_hours;
    m = (byte)t.TDAT_minutes;
    s = (byte)t.TDAT_seconds;
    if (h == NOT_PARSED)
        h = 0;
    if (m == NOT_PARSED)
        m = 0;
    if (s == NOT_PARSED)
        s = 0;
    /* (the asm went on also if this failed) */
    (void)FloatGetTimeNumber(h, m, s);
    return 0;
}

/* FloatGetDateTimeParams: the date and time of the number (FFDT_FROM_ADDR)
 * or of the frame.  1 (carry) if the number is no date or time: the
 * result is then "error". */
static Boolean FloatGetDateTimeParams(FFA_stackFrame *frame, char *resultString,
                                      FloatNum *number, TimerDateAndTime *t)
{
    FloatFloatToDateTimeParams *p = &frame->FFA_dateTime.FFA_dateTimeParams;
    word fmt = p->FFA_dateTimeFlags & FFDT_FORMAT;
    dword v;

    t->TDAT_year = t->TDAT_month = t->TDAT_day = 0;
    t->TDAT_dayOfWeek = (DayOfTheWeek)0;
    t->TDAT_hours = t->TDAT_minutes = t->TDAT_seconds = 0;

    if (!(p->FFA_dateTimeFlags & FFDT_FROM_ADDR)) {
        t->TDAT_year = p->FFA_year;
        t->TDAT_month = p->FFA_month;
        t->TDAT_day = p->FFA_day;
        t->TDAT_dayOfWeek = (DayOfTheWeek)p->FFA_weekday;
        t->TDAT_hours = p->FFA_hours;
        t->TDAT_minutes = p->FFA_minutes;
        t->TDAT_seconds = p->FFA_seconds;
        return FALSE;
    }

    (void)FloatPushNumber(number);
    if (fmt < DTF_START_TIME_FORMATS) {
        byte month = 0, day = 0;
        sword c;
        FloatTrunc();
        FloatWordToFloat(DATE_NUMBER_MIN);
        c = FloatComp();
        FloatDrop();
        if (c < 0)
            goto error;
        FloatDwordToFloat(DATE_NUMBER_MAX);
        c = FloatComp();
        FloatDrop();
        if (c > 0)
            goto error;
        FloatDup();                     /* the weekday: trunc MOD 7 */
        FloatTrunc();
        FloatWordToFloat(7);
        FloatMod();
        (void)FpFloatToDword(&v);
        t->TDAT_dayOfWeek = (DayOfTheWeek)(byte)v;
        FloatDup();
        (void)DateNumberGetMonthAndDay(&month, &day);
        t->TDAT_month = month;
        t->TDAT_day = day;
        t->TDAT_year = FloatDateNumberGetYear();
        return FALSE;
    } else {
        byte h, m, s;
        Float0();
        if (FloatComp() < 0) {
            FloatDrop();
            goto error;
        }
        FloatDrop();
        FloatDup();
        FloatTimeNumberGetHour();
        (void)FpFloatToDword(&v);
        h = (byte)v;
        if (h > HOUR_MAX)
            goto error;
        FloatDup();
        FloatTimeNumberGetMinutes();
        (void)FpFloatToDword(&v);
        m = (byte)v;
        if (m > MINUTE_MAX)
            goto error;
        FloatDup();
        FloatTimeNumberGetSeconds();
        (void)FpFloatToDword(&v);
        s = (byte)v;
        if (s > SECOND_MAX)
            goto error;
        FloatDrop();
        t->TDAT_hours = h;
        t->TDAT_minutes = m;
        t->TDAT_seconds = s;
        return FALSE;
    }

error:
    FloatCopyErrorStr(resultString);
    FloatDrop();
    return TRUE;
}

/* FloatFloatToDateTime: FloatFloatToAscii of a date or time format
 * (FFAF_FLOAT_RESERVED, FFDT_FORMAT the DateTimeFormat).  1 (carry) on
 * an error ("error" is in the buffer); else *numChars is the length. */
Boolean FloatFloatToDateTime(FFA_stackFrame *frame, char *resultString,
                             FloatNum *number, word *numChars)
{
    TimerDateAndTime t;
    word fmt = frame->FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags &
               FFDT_FORMAT;

    if (FloatGetDateTimeParams(frame, resultString, number, &t))
        return TRUE;
    *numChars = LocalFormatDateTime(resultString, (DateTimeFormat)fmt, &t);
    return FALSE;
}
