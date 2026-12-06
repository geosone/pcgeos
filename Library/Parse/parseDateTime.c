/*
 * parseDateTime.c -- after parseDateTime.asm: the date and time
 * functions.  A date number counts the days from 1 January 1900 (1) to
 * 31 December 2099 (73050); a time number is the fraction of the day.
 *
 * The Math routines gave their errors in the carry, with the code of
 * the math library's FLOAT_GEN_ERR; here PSEE_FLOAT_GEN_ERR.
 */
#include "parseInt.h"

/* DATE(year, month, day): a year below 100 is one of the 1900s */
Boolean FunctionDate(EvalParameters *ep, word nArgs)
{
    word n = nArgs, day, month, year;
    Boolean err;

    err = FunctionCheckNNumericArgs(ep, n, 3) || GetByteArg(ep, &n, &day) ||
	GetByteArg(ep, &n, &month) || GetWordArg(ep, &n, &year);
    if (!err) {
	if ((sword) year < 100)
	    year += 1900;
	if (FloatGetDateNumber(year, (byte) month, (byte) day))
	    err = EvalError(ep, PSEE_FLOAT_GEN_ERR);
    }
    return FunctionCleanUpDateOp(ep, n, err);
}

/* DATEVALUE(text) */
Boolean FunctionDateValue(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1StringArg(ep, nArgs);

    if (!err && FloatStringGetDateNumber(ASE_STRING(ep->EP_argStack)) ==
	0xffff)
	err = EvalError(ep, PSEE_FLOAT_GEN_ERR);
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

/* the month and day of the date number on top; TRUE if it is none */
static Boolean MonthAndDay(byte *month, byte *day)
{
    *month = 0;
    FloatTrunc();
    FloatDateNumberGetMonthAndDay(month, day);
    return !*month;
}

Boolean FunctionDay(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);
    byte month, day;

    if (!err) {
	if (MonthAndDay(&month, &day))
	    err = EvalError(ep, PSEE_GEN_ERR);
	else
	    FloatWordToFloat(day);
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

Boolean FunctionMonth(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);
    byte month, day;

    if (!err) {
	if (MonthAndDay(&month, &day))
	    err = EvalError(ep, PSEE_GEN_ERR);
	else
	    FloatWordToFloat(month);
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

Boolean FunctionYear(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);
    word year;

    if (!err) {
	FloatTrunc();
	year = FloatDateNumberGetYear();
	if (year == FLOAT_GEN_ERR)
	    err = EvalError(ep, PSEE_FLOAT_GEN_ERR);
	else
	    FloatWordToFloat(year);
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

/* WEEKDAY(date): 1 for Sunday to 7 for Saturday */
Boolean FunctionWeekday(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err) {
	FloatDateNumberGetWeekday();
	err = ParseFloatError(ep);
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

/*
 * A part of the time number on top, an error above max.  (HOUR checks
 * against MINUTE_MAX, as the asm did.)
 */
static Boolean TimePart(EvalParameters *ep, word nArgs, void (*get)(void),
			word max)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err) {
	FloatFrac();
	get();
	err = ParseFloatError(ep);
	if (!err) {
	    FloatDup();
	    FloatWordToFloat(max);
	    if (FloatCompAndDrop() > 0)
		err = EvalError(ep, PSEE_GEN_ERR);
	}
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

Boolean FunctionHour(EvalParameters *ep, word nArgs)
{
    return TimePart(ep, nArgs, FloatTimeNumberGetHour, MINUTE_MAX);
}

Boolean FunctionMinute(EvalParameters *ep, word nArgs)
{
    return TimePart(ep, nArgs, FloatTimeNumberGetMinutes, MINUTE_MAX);
}

Boolean FunctionSecond(EvalParameters *ep, word nArgs)
{
    return TimePart(ep, nArgs, FloatTimeNumberGetSeconds, SECOND_MAX);
}

/* TIME(hours, minutes, seconds) */
Boolean FunctionTime(EvalParameters *ep, word nArgs)
{
    word n = nArgs, seconds, minutes, hours;
    Boolean err;

    err = FunctionCheckNNumericArgs(ep, n, 3) ||
	GetByteArg(ep, &n, &seconds) || GetByteArg(ep, &n, &minutes) ||
	GetByteArg(ep, &n, &hours);
    if (!err && FloatGetTimeNumber((byte) hours, (byte) minutes,
				   (byte) seconds))
	err = EvalError(ep, PSEE_FLOAT_GEN_ERR);
    return FunctionCleanUpDateOp(ep, n, err);
}

/* TIMEVALUE(text) */
Boolean FunctionTimeValue(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1StringArg(ep, nArgs);

    if (!err && FloatStringGetTimeNumber(ASE_STRING(ep->EP_argStack)) ==
	0xffff)
	err = EvalError(ep, PSEE_FLOAT_GEN_ERR);
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

/* NOW(): the date and time number of the clock */
Boolean FunctionNow(EvalParameters *ep, word nArgs)
{
    TimerDateAndTime t;
    Boolean err = FunctionCheck0Args(ep, nArgs);

    if (!err) {
	TimerGetDateAndTime(&t);
	(void) FloatGetDateNumber(t.TDAT_year, (byte) t.TDAT_month,
				  (byte) t.TDAT_day);
	(void) FloatGetTimeNumber((byte) t.TDAT_hours, (byte) t.TDAT_minutes,
				  (byte) t.TDAT_seconds);
	FloatAdd();
    }
    return FunctionCleanUpDateOp(ep, nArgs, err);
}

/* TODAY(): the date number of the clock */
Boolean FunctionToday(EvalParameters *ep, word nArgs)
{
    if (FunctionCheck0Args(ep, nArgs))
	return FunctionCleanUpDateOp(ep, nArgs, TRUE);
    (void) FunctionNow(ep, nArgs);
    FloatTrunc();
    return FALSE;
}
