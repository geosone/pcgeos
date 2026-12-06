/*
 * parseFunctionUtils.c -- after parseFunctionUtils.asm: what the
 * functions share (checking and replacing their arguments, going
 * through lists of arguments and ranges), and the names, arguments and
 * descriptions of the functions for the UI.
 *
 * Port32: the asm's functionEnv locals, which the routines it called
 * reached through bp, are a FunctionEnv (parseInt.h).  The FunctionArgs
 * resource (the argument lists and descriptions, in English) is a table
 * of strings here.
 */
#include "parseInt.h"

/* ------------------------------------------------------------------ */
/* lists of arguments */

void InitFunctionEnv(FunctionEnv *fe, EvalParameters *ep, word nArgs)
{
    memset(fe, 0, sizeof(*fe));
    fe->FE_ep = ep;
    fe->FE_numArgs = nArgs;
}

/* the routine of the function on the number on top of the float stack */
static Boolean DoOperation(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    Boolean err;

    if ((ASE_TYPE(ep->EP_argStack) & ESAT_EMPTY) && fe->FE_ignoreEmpty) {
	FloatDrop();
	return FALSE;
    }
    fe->FE_cellCount++;
    if (fe->FE_argsReq > fe->FE_cellCount)
	return FALSE;
    if (fe->FE_routine) {
	err = fe->FE_routine(fe);
    } else if (fe->FE_floatOp) {
	fe->FE_floatOp();
	err = ParseFloatError(ep);
    } else {
	return FALSE;
    }
    if (err)
	fe->FE_errorCode = ep->EP_error;
    return err;
}

/*
 * A cell of a range onto the float stack (its argument dropped):
 * errors and other types stop, unless FE_nonNumsOK lets the types pass.
 * (After an error of the callback the asm took the type and error from
 * the row it had in dx; so here.)
 */
static Boolean DerefCell(FunctionEnv *fe, word row, word column)
{
    EvalParameters *ep = fe->FE_ep;
    EvalStackArgumentType type;
    byte code = 0, argError;
    Boolean err;

    if (CallDerefCell(ep, row, column, DF_DONT_POP_ARGUMENT)) {
	err = TRUE;
	code = ep->EP_error;
	type = (byte) row;
	argError = (byte) (row >> 8);
    } else {
	err = FALSE;
	type = ASE_TYPE(ep->EP_argStack);
	argError = ASE_ERROR(ep->EP_argStack);
	if (!(type & ESAT_NUMBER)) {
	    code = PSEE_WRONG_TYPE;
	    err = TRUE;
	}
	Pop1Arg(ep);
    }
    fe->FE_curArgType = type;
    if (err) {
	if (!fe->FE_nonNumsOK || (type & ESAT_ERROR)) {
	    if (fe->FE_nonNumsOK) {
		code = argError;
		fe->FE_errorPropagated = TRUE;
	    }
	    fe->FE_errorCode = code;
	    return EvalError(ep, code);
	}
    }
    if (!(type & ESAT_EMPTY))
	fe->FE_numCount++;
    return FALSE;
}

static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
RangeEnumCallback(RangeEnumCallbackParams p)
{
    FunctionEnv *fe = p.RECP_params->REP_locals;
    Boolean halt;

    halt = DerefCell(fe, p.RECP_row, p.RECP_column) || DoOperation(fe);
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(halt, p.RECP_rangeFlags);
}

/* the cells of the range on top, one by one */
Boolean DoRangeEnum(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    byte *arg = ep->EP_argStack;
    CRangeEnumParams crep;

    memset(&crep, 0, sizeof(crep));
    crep.CREP_params.REP_bounds.R_top = (sword) (ParseGetWord(arg + 1) & CRC_VALUE);
    crep.CREP_params.REP_bounds.R_left = (sword) (ParseGetWord(arg + 3) & CRC_VALUE);
    crep.CREP_params.REP_bounds.R_bottom = (sword) (ParseGetWord(arg + 5) & CRC_VALUE);
    crep.CREP_params.REP_bounds.R_right = (sword) (ParseGetWord(arg + 7) & CRC_VALUE);
    crep.CREP_params.REP_callback = RangeEnumCallback;
    crep.CREP_params.REP_locals = fe;
    (void) RangeEnum((CellFunctionParameters *) ep->EP_common.CP_cellParams,
		     &crep, fe->FE_cellRef);
    if (fe->FE_errorCode)
	return EvalError(ep, fe->FE_errorCode);
    return FALSE;
}

/* enough numbers for the routine (or the one, if it may be returned)? */
static Boolean CheckCellCount(FunctionEnv *fe)
{
    if ((sword) fe->FE_cellCount >= (sword) fe->FE_argsReq)
	return FALSE;
    return fe->FE_cellCount != 1 || !fe->FE_returnSingleArg;
}

/*
 * The routine over the numbers of the FE_numArgs arguments (ranges cell
 * by cell); FE_numArgs is left the count of those not done.
 */
Boolean ProcessListOfArgs(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    word n = fe->FE_numArgs;
    byte *arg, code;

    for (; n; n--) {
	arg = ep->EP_argStack;
	if (ASE_TYPE(arg) & ESAT_NUMBER) {
	    if (DoOperation(fe)) {
		code = ep->EP_error;
		goto error;
	    }
	} else if (ASE_TYPE(arg) & ESAT_RANGE) {
	    if (DoRangeEnum(fe)) {
		code = ep->EP_error;
		goto error;
	    }
	} else if (ASE_TYPE(arg) & ESAT_ERROR) {
	    code = ASE_ERROR(arg);
	    fe->FE_errorPropagated = TRUE;
	    goto error;
	} else {
	    code = PSEE_WRONG_TYPE;
	    goto error;
	}
	Pop1Arg(ep);
    }
    if (CheckCellCount(fe)) {
	code = PSEE_BAD_ARG_COUNT;
	goto error;
    }
    fe->FE_numArgs = n;
    return FALSE;
error:
    fe->FE_errorCode = code;
    fe->FE_numArgs = n;
    return EvalError(ep, code);
}

/* the number of an argument is not needed: drop it */
static void ConsumeOneNumericArg(EvalParameters *ep)
{
    if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	FloatDrop();
}

/* count the non-empty arguments (ranges cell by cell) */
Boolean CountNonEmptyInListOfArgs(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    word n = fe->FE_numArgs;
    byte *arg, code;

    EC_ERROR_IF(fe->FE_numCount, FUNCTION_ASSERTION_FAILED);
    for (; n; n--) {
	arg = ep->EP_argStack;
	if (ASE_TYPE(arg) & ESAT_RANGE) {
	    if (DoRangeEnum(fe)) {
		code = ep->EP_error;
		goto error;
	    }
	} else if (ASE_TYPE(arg) & ESAT_ERROR) {
	    code = ASE_ERROR(arg);
	    fe->FE_errorPropagated = TRUE;
	    goto error;
	} else if (!(ASE_TYPE(arg) & ESAT_EMPTY)) {
	    fe->FE_numCount++;
	}
	ConsumeOneNumericArg(ep);
	Pop1Arg(ep);
    }
    if (CheckCellCount(fe)) {
	code = PSEE_BAD_ARG_COUNT;
	goto error;
    }
    fe->FE_numArgs = n;
    return FALSE;
error:
    fe->FE_errorCode = code;
    fe->FE_numArgs = n;
    return EvalError(ep, code);
}

/* ------------------------------------------------------------------ */
/* checking the arguments */

/* TRUE (and the error) unless the argument is of one of the types */
Boolean FunctionCheckArgType(EvalParameters *ep, const byte *arg,
			     EvalStackArgumentType types)
{
    if (ASE_TYPE(arg) & types)
	return FALSE;
    if (ASE_TYPE(arg) & ESAT_ERROR)
	return EvalError(ep, ASE_ERROR(arg));
    return EvalError(ep, PSEE_WRONG_TYPE);
}

Boolean FunctionCheck0Args(EvalParameters *ep, word nArgs)
{
    return nArgs ? EvalError(ep, PSEE_BAD_ARG_COUNT) : FALSE;
}

Boolean FunctionCheckNArgs(EvalParameters *ep, word nArgs, word n)
{
    return nArgs != n ? EvalError(ep, PSEE_BAD_ARG_COUNT) : FALSE;
}

/* exactly n arguments, numbers */
Boolean FunctionCheckNNumericArgs(EvalParameters *ep, word nArgs, word n)
{
    byte *save = ep->EP_argStack;
    Boolean err = FALSE;

    if (nArgs != n)
	return EvalError(ep, PSEE_BAD_ARG_COUNT);
    while (n--) {
	err = FunctionCheckArgType(ep, ep->EP_argStack, ESAT_NUMBER);
	if (err)
	    break;
	Pop1Arg(ep);
    }
    ep->EP_argStack = save;
    return err;
}

Boolean FunctionCheck1NumericArg(EvalParameters *ep, word nArgs)
{
    return FunctionCheckNNumericArgs(ep, nArgs, 1);
}

/* exactly n arguments, numbers not below zero */
Boolean FunctionCheckNNonNegativeNumericArgs(EvalParameters *ep, word nArgs,
					     word n)
{
    word i;

    if (FunctionCheckNNumericArgs(ep, nArgs, n))
	return TRUE;
    for (i = n; i; i--) {
	FloatPick(i);
	if (FloatLt0())
	    return EvalError(ep, PSEE_NUMBER_OUT_OF_RANGE);
    }
    return FALSE;
}

Boolean FunctionCheck1RangeArg(EvalParameters *ep, word nArgs)
{
    if (nArgs != 1)
	return EvalError(ep, PSEE_BAD_ARG_COUNT);
    return FunctionCheckArgType(ep, ep->EP_argStack, ESAT_RANGE);
}

Boolean FunctionCheck1StringArg(EvalParameters *ep, word nArgs)
{
    if (nArgs != 1)
	return EvalError(ep, PSEE_BAD_ARG_COUNT);
    return FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING);
}

/* at least n numbers on the float stack */
Boolean FunctionCheckIntermediateResultCount(EvalParameters *ep, word n)
{
    if (n > FloatDepth())
	return EvalError(ep, PSEE_BAD_ARG_COUNT);
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* the result */

/* replace the arguments with one of the type (its number is on the
 * float stack) */
Boolean ArgStackPopAndLeaveArgType(EvalParameters *ep, word nArgs,
				   EvalStackArgumentType type)
{
    ParserEvalPopNArgs(ep, nArgs);
    return ParserEvalPushArgument(ep, type, 0);
}

/* the result of a number function, or its error */
Boolean FunctionCleanUpNumOp(EvalParameters *ep, word nArgs, Boolean err)
{
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    return ArgStackPopAndLeaveArgType(ep, nArgs, ESAT_NUMBER);
}

Boolean FunctionCleanUpNumOpWithFunctionEnv(FunctionEnv *fe, Boolean err)
{
    return FunctionCleanUpNumOp(fe->FE_ep, fe->FE_numArgs, err);
}

#define ESAT_BOOLEAN	((NT_BOOLEAN) | ESAT_NUMBER)
#define ESAT_DATE_TIME	((NT_DATE_TIME) | ESAT_NUMBER)

Boolean FunctionCleanUpBooleanOp(EvalParameters *ep, word nArgs, Boolean err)
{
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    return ArgStackPopAndLeaveArgType(ep, nArgs, ESAT_BOOLEAN);
}

Boolean FunctionCleanUpDateOp(EvalParameters *ep, word nArgs, Boolean err)
{
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    return ArgStackPopAndLeaveArgType(ep, nArgs, ESAT_DATE_TIME);
}

/* the number on top as a boolean (1 unless 0) */
Boolean FunctionChangeArgToBoolean(EvalParameters *ep, Boolean err)
{
    if (err)
	return TRUE;
    if (ASE_TYPE(ep->EP_argStack) & ESAT_ERROR)
	return FALSE;
    EC_ERROR_IF(!(ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER),
		BOOLEAN_FUNCTION_EXPECTED_A_NUMBER);
    if (FloatEq0())
	Float0();
    else
	Float1();
    ASE_TYPE(ep->EP_argStack) = ESAT_BOOLEAN;
    return FALSE;
}

Boolean FunctionReturnFalse(EvalParameters *ep, word nArgs, Boolean err)
{
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    Float0();
    return ArgStackPopAndLeaveArgType(ep, nArgs, ESAT_BOOLEAN);
}

Boolean FunctionReturnTrue(EvalParameters *ep, word nArgs, Boolean err)
{
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    Float1();
    return ArgStackPopAndLeaveArgType(ep, nArgs, ESAT_BOOLEAN);
}

/* ------------------------------------------------------------------ */
/* number arguments as integers: popped in any case, *nArgs one less */

Boolean GetWordArg(EvalParameters *ep, word *nArgs, word *value)
{
    Boolean err;
    sdword d;

    err = FunctionCheckArgType(ep, ep->EP_argStack, ESAT_NUMBER);
    if (!err) {
	d = FloatFloatToDword();
	*value = (word) d;
	if ((word) ((dword) d >> 16))
	    err = EvalError(ep, PSEE_GEN_ERR);
    }
    Pop1Arg(ep);
    (*nArgs)--;
    return err;
}

Boolean GetByteArg(EvalParameters *ep, word *nArgs, word *value)
{
    if (GetWordArg(ep, nArgs, value))
	return TRUE;
    if (*value >> 8)
	return EvalError(ep, PSEE_GEN_ERR);
    return FALSE;
}

/* a count or position in a string */
Boolean StringOpGetIntArg(EvalParameters *ep, word *nArgs, word *value)
{
    if (GetWordArg(ep, nArgs, value))
	return TRUE;
    if (*value > MAX_STRING_LENGTH)
	return EvalError(ep, PSEE_GEN_ERR);
    return FALSE;
}

/* the string argument on top replaced with the string */
Boolean ReplaceWithString(EvalParameters *ep, const char *buf, word len)
{
    EC_ERROR_IF(len > MAX_STRING_LENGTH, PARSE_STRING_TOO_LONG);
    Pop1Arg(ep);
    return ParserEvalPushStringConstant(ep, buf, len);
}

/* the bounds of the range argument */
void InitRangeInfo(RangeInfo *ri, const byte *arg)
{
    EC_ERROR_IF(!(ASE_TYPE(arg) & ESAT_RANGE), FUNCTION_ASSERTION_FAILED);
    ri->RIS_rowTop = ParseGetWord(arg + 1) & CRC_VALUE;
    ri->RIS_columnLeft = ParseGetWord(arg + 3) & CRC_VALUE;
    ri->RIS_rowBot = ParseGetWord(arg + 5) & CRC_VALUE;
    ri->RIS_columnRight = ParseGetWord(arg + 7) & CRC_VALUE;
}

/* ------------------------------------------------------------------ */
/* the functions for the UI: index n among those of a type (FunctionType
 * flags), in the order of funcTable */

static const FunctionType funcTypeTable[NUM_FUNCTIONS] = {
    FT_MATH,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_LOGICAL,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_STATISTICAL,
    FT_STRING,
    FT_INFORMATION,
    FT_STRING,
    FT_STRING,
    FT_INFORMATION,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_INFORMATION,
    FT_FINANCIAL,
    FT_TIME_DATE,
    FT_TIME_DATE,
    FT_TIME_DATE,
    FT_FINANCIAL,
    FT_TRIGONOMETRIC,
    FT_INFORMATION,
    FT_STRING,
    FT_MATH,
    FT_MATH,
    FT_LOGICAL,
    FT_PRINT,
    FT_STRING,
    FT_FINANCIAL,
    FT_INFORMATION,
    FT_TIME_DATE,
    FT_LOGICAL,
    FT_INFORMATION,
    FT_MATH,
    FT_FINANCIAL,
    FT_INFORMATION,
    FT_INFORMATION,
    FT_INFORMATION,
    FT_STRING,
    FT_STRING,
    FT_MATH,
    FT_MATH,
    FT_STRING,
    FT_STATISTICAL,
    FT_STRING,
    FT_STATISTICAL,
    FT_TIME_DATE,
    FT_MATH,
    FT_TIME_DATE,
    FT_INFORMATION,
    FT_INFORMATION,
    FT_TIME_DATE,
    FT_FINANCIAL,
    FT_LOGICAL,
    FT_PRINT,
    FT_PRINT,
    FT_TRIGONOMETRIC,
    FT_FINANCIAL,
    FT_MATH,
    FT_STRING,
    FT_FINANCIAL,
    FT_TRIGONOMETRIC,
    FT_STATISTICAL,
    FT_STATISTICAL,
    FT_FINANCIAL,
    FT_STRING,
    FT_STRING,
    FT_STRING,
    FT_MATH,
    FT_INFORMATION,
    FT_TIME_DATE,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_FINANCIAL,
    FT_MATH,
    FT_STATISTICAL,
    FT_STATISTICAL,
    FT_STRING,
    FT_MATH,
    FT_FINANCIAL,
    FT_TRIGONOMETRIC,
    FT_TRIGONOMETRIC,
    FT_FINANCIAL,
    FT_TIME_DATE,
    FT_TIME_DATE,
    FT_TIME_DATE,
    FT_STRING,
    FT_LOGICAL,
    FT_MATH,
    FT_STRING,
    FT_STRING,
    FT_STATISTICAL,
    FT_STATISTICAL,
    FT_INFORMATION,
    FT_TIME_DATE,
    FT_TIME_DATE
};

static const char ValueArgs[] = "(value)";
static const char ListArgs[] = "(value1,value2,...)";
static const char LogicalArgs[] = "(logical1,logical2,...)";
static const char TrigArgs[] = "(angle)";
static const char StringArgs[] = "(string)";
static const char NoneArgs[] = "()";
static const char RangeArgs[] = "(range)";
static const char DateArgs[] = "(date_value)";
static const char TimeArgs[] = "(time_value)";
static const char StringNArgs[] = "(string,num)";
static const char LookupArgs[] = "(value,range,offset)";
static const char ROUNDArgs[] = "(value,places)";
static const char MODArgs[] = "(value,divisor)";
static const char MIDArgs[] = "(string,start,num)";
static const char REPLACEArgs[] = "(original,start,num,replace)";
static const char SLNArgs[] = "(cost,salvage,life)";
static const char SYDArgs[] = "(cost,salvage,life,period)";
static const char STRINGArgs[] = "(value,N)";
static const char DATEArgs[] = "(year,month,day)";
static const char TIMEArgs[] = "(hour,minute,second)";
static const char ATAN2Args[] = "(x,y)";
static const char INDEXArgs[] = "(range,column_offset,row_offset)";
static const char IFArgs[] = "(logical,true_value,false_value)";
static const char CHOOSEArgs[] = "(index,value1,value2,...)";
static const char FVArgs[] = "(payments,interest,term)";
static const char IRRArgs[] = "(guess,range)";
static const char NPVArgs[] = "(interest,range)";
static const char PMTArgs[] = "(principal,interest,term)";
static const char PVArgs[] = "(payments,interest,term)";
static const char RATEArgs[] = "(future_value,present_value,term)";
static const char CTERMArgs[] = "(interest,future_value,present_value)";
static const char TERMArgs[] = "(payments,interest,future_value)";
static const char DDBArgs[] = "(cost,salvage,life,period)";
static const char EXACTArgs[] = "(string1,string2)";
static const char FINDArgs[] = "(substring,string,start)";
static const char DEGREESArgs[] = "(radians)";
static const char RADIANSArgs[] = "(degrees)";

static const char *const funcArgsTable[NUM_FUNCTIONS] = {
    ValueArgs,
    ValueArgs,
    ValueArgs,
    LogicalArgs,
    ValueArgs,
    ValueArgs,
    ValueArgs,
    ATAN2Args,
    ValueArgs,
    ListArgs,
    ValueArgs,
    CHOOSEArgs,
    StringArgs,
    StringArgs,
    RangeArgs,
    TrigArgs,
    TrigArgs,
    ListArgs,
    CTERMArgs,
    DATEArgs,
    StringArgs,
    DateArgs,
    DDBArgs,
    DEGREESArgs,
    NoneArgs,
    EXACTArgs,
    ValueArgs,
    ValueArgs,
    NoneArgs,
    NoneArgs,
    FINDArgs,
    FVArgs,
    LookupArgs,
    TimeArgs,
    IFArgs,
    INDEXArgs,
    ValueArgs,
    IRRArgs,
    ValueArgs,
    ValueArgs,
    ValueArgs,
    StringNArgs,
    StringArgs,
    ValueArgs,
    ValueArgs,
    StringArgs,
    ListArgs,
    MIDArgs,
    ListArgs,
    TimeArgs,
    MODArgs,
    DateArgs,
    RangeArgs,
    NoneArgs,
    NoneArgs,
    NPVArgs,
    LogicalArgs,
    NoneArgs,
    NoneArgs,
    NoneArgs,
    PMTArgs,
    ListArgs,
    StringArgs,
    PVArgs,
    RADIANSArgs,
    ValueArgs,
    NoneArgs,
    RATEArgs,
    StringNArgs,
    REPLACEArgs,
    StringNArgs,
    ROUNDArgs,
    RangeArgs,
    TimeArgs,
    TrigArgs,
    TrigArgs,
    SLNArgs,
    ValueArgs,
    ListArgs,
    ListArgs,
    STRINGArgs,
    ListArgs,
    SYDArgs,
    TrigArgs,
    TrigArgs,
    TERMArgs,
    TIMEArgs,
    StringArgs,
    NoneArgs,
    StringArgs,
    NoneArgs,
    ValueArgs,
    StringArgs,
    StringArgs,
    ListArgs,
    ListArgs,
    LookupArgs,
    DateArgs,
    DateArgs
};

static const char *const funcDescTable[NUM_FUNCTIONS] = {
    "Absolute value",
    "Arc cosine",
    "Hyperbolic arc cosine",
    "Logical AND",
    "Arc sine",
    "Hyperbolic arc sine",
    "Arc tangent",
    "Four-quadrant arc tangent",
    "Hyperbolic arc tangent",
    "Average of numbers",
    "Character for given code",
    "Choose from argument list",
    "Remove control characters from string",
    "Return code for a given character",
    "Number of columns in a range",
    "Cosine",
    "Hyperbolic cosine",
    "Count number of items in list",
    "Number of periods for investment to grow",
    "Calculate date value from year, month, day",
    "Calculate date value from a date string",
    "Get day from date value",
    "Depreciation using double-declining balance",
    "Convert radians to degrees",
    "Return #ERROR#",
    "Compare two strings",
    "Exponential \321 e to a power",
    "Factorial",
    "Logical FALSE value",
    "Name of document",
    "Find substring in string",
    "Future value of an investment",
    "Look up value in horizontal table",
    "Calculate hours from time value",
    "Return one value if true, else other value",
    "Value of cell in range",
    "Integer portion of a value",
    "Internal rate of return",
    "Return TRUE if expression is an error",
    "Return TRUE if expression is a number",
    "Return TRUE if expression is a string",
    "Return first characters of a string",
    "Length of a string",
    "Natural logarithm of a number",
    "Logarithm base 10 of a number",
    "Downcase a string",
    "Maximum of numbers",
    "Return middle characters of a string",
    "Minimum of numbers",
    "Calculate minutes from time value",
    "Remainder from division",
    "Calculate month from date value",
    "Return value from start of range",
    "Returns #N/A# error",
    "Current time",
    "Net present value",
    "Logical OR",
    "Current page of document",
    "Total pages in document",
    "\271 \321 pi",
    "Payment for loan",
    "Product of values",
    "Capitalize string appropriately",
    "Present value",
    "Convert degrees to radians",
    "Random value from zero to N-1",
    "Random value from zero to one",
    "Interest rate required for future value",
    "Repeat string",
    "Replace characters in a string",
    "Return last characters of a string",
    "Round to N places",
    "Number of rows in a range",
    "Calculate seconds from time value",
    "Sine",
    "Hyperbolic sine",
    "Depreciation using straight-line",
    "Square root",
    "Standard deviation of sample",
    "Standard deviation of population",
    "Convert value into string",
    "Sum of numbers",
    "Sum of year's digits depreciation allowance",
    "Tangent",
    "Hyperbolic tangent",
    "Number of periods for investment to grow",
    "Calculate time value from hours, mins, secs",
    "Calculate time value from a string",
    "Date value for today",
    "Remove extra spaces",
    "Logical TRUE value",
    "Truncate to nearest integer",
    "Upcase string",
    "Convert string to a value",
    "Variance of sample",
    "Variance of population",
    "Look up value in vertical table",
    "Calculate day of week from datevalue",
    "Calculate year from datevalue"
};

word _pascal ParserGetNumberOfFunctions(FunctionType funcType)
{
    word i, n = 0;

    for (i = 0; i < NUM_FUNCTIONS; i++)
	if (funcTypeTable[i] & funcType)
	    n++;
    return n;
}

/* the index in funcTable of the nth function of the type */
static word FuncTypeToNum(FunctionType funcType, word n)
{
    word i;

    for (i = 0; ; i++) {
	EC_ERROR_IF(i >= NUM_FUNCTIONS, ILLEGAL_FUNCTION_INDEX);
	if (funcTypeTable[i] & funcType) {
	    if (!n)
		return i;
	    n--;
	}
    }
}

/* the name, null-terminated; returns its length */
word _pascal ParserGetFunctionMoniker(FunctionID funcNum, FunctionType funcType,
				      char *textPtr)
{
    const char *name = funcTable[FuncTypeToNum(funcType, funcNum)];
    word len = (byte) name[0];

    memcpy(textPtr, name + 1, len);
    textPtr[len] = 0;
    return len;
}

/* the arguments, the list separator for the commas; returns the length */
word _pascal ParserGetFunctionArgs(FunctionID funcNum, FunctionType funcType,
				   char *textPtr)
{
    const char *s = funcArgsTable[FuncTypeToNum(funcType, funcNum)];
    word len = 0;

    for (; *s; s++, len++)
	textPtr[len] = *s == ',' ? listSep : *s;
    textPtr[len] = 0;
    return len;
}

/* the description; returns its length */
word _pascal ParserGetFunctionDescription(FunctionID funcNum, FunctionType funcType,
					  char *textPtr)
{
    const char *s = funcDescTable[FuncTypeToNum(funcType, funcNum)];
    word len = LocalStringLength(s);

    memcpy(textPtr, s, (size_t) len + 1);
    return len;
}
