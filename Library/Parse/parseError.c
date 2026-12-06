/*
 * parseError.c -- after parseError.asm and the ErrorMessages resource of
 * parseStrings.ui: the text of an error.
 *
 * The asm took the chunk of the resource by the error code, in the order
 * of the chunks; that order is not the one of the codes after
 * PSEE_GEN_ERR (PSEE_NA gave "Positive infinity", PSEE_TOO_MANY_
 * DEPENDENCIES "Negative infinity"), and the float errors (250...) were
 * past the chunks.  Port32 keeps the order of the chunks for the codes
 * below 33, as the 16-bit library shows them, and gives the float
 * errors their texts.
 */
#include "parseInt.h"

/* the chunks of ErrorMessages, in their order */
static const char *const errorMessages[] = {
    /* err_badNumber */
    "The formula you have entered has a mistake. It may contain a "
    "typo with a numerical digit or other error. Check the formula "
    "carefully for errors.\r\rError Code: PL-01",
    /* err_badCellReference */
    "The formula you have entered has a mistake. It may contain an "
    "invalid cell reference or other error. Check the formula "
    "carefully for errors.\r\rError Code: PL-02",
    /* err_noCloseQuote */
    "There is a missing or extra quotation mark. Ensure that you "
    "have an equal number of opening and closing quotation "
    "marks.\r\rError Code: PL-03",
    /* err_columnTooLarge */
    "The formula you have entered has a mistake. There may be a "
    "cell reference that is too large. The column and cell of a "
    "cell reference cannot be greater than IV:8192.\r\rError Code: "
    "PL-04",
    /* err_rowTooLarge */
    "The formula you have entered has a mistake. There may be a "
    "cell reference that is too large. The column and cell of a "
    "cell reference cannot be greater than IV:8192.\r\rError Code: "
    "PL-05",
    /* err_illegalToken */
    "The formula you have entered has a mistake. It may contain a "
    "function, cell reference, or operator that does not exist or "
    "is not allowed. Check the formula carefully for "
    "errors.\r\rError Code: PL-06",
    /* err_general */
    "The formula you have entered has a mistake. Check the formula "
    "carefully for errors.\r\rError Code: PL-07",
    /* err_tooManyTokens */
    "This formula is too complex (too many operators and "
    "functions). Try breaking it down into smaller parts or "
    "simplifying it.\r\rError Code: PL-08",
    /* err_expectedOpenParen */
    "The formula you have entered has a mistake. It may be that a "
    "function in this formula is missing an opening or closing "
    "parenthesis. Check the formula carefully for matching "
    "parentheses.\r\rError Code: PL-09",
    /* err_expectedCloseParen */
    "The formula you have entered has a mistake. It may be that a "
    "function in this formula is missing an opening or closing "
    "parenthesis. Check the formula carefully for matching "
    "parentheses.",
    /* err_badExpression */
    "This formula is incomplete or has a mistake. Check the "
    "formula carefully for errors.",
    /* err_expectedEOE */
    "This formula is incomplete or has a mistake. Check the "
    "formula carefully for errors.",
    /* err_missingCloseParen */
    "There is a mistake in this formula. It may have  a missing or "
    "extra parenthesis. Ensure that you have an equal number of "
    "opening and closing parentheses.",
    /* err_unknownIdentifier */
    "The formula you have entered has a mistake. It may contain a "
    "function, cell reference, or operator that does exist or is "
    "not allowed. Check the formula carefully for errors.",
    /* err_notEnoughNameSpace */
    "There are names in this formula that have not yet been "
    "defined. But they can't be defined because there are already "
    "too many. you will need to delete some unused names or use "
    "regular cell references in this formula to continue.\r\rError "
    "Code: PL-10",
    /* err_outOfStackSpace */
    "This formula is too complex (out of stack space). Try "
    "breaking it down into smaller parts or simplifying "
    "it.\r\rError Code: PL-11",
    /* err_tooMuchNesting */
    "There are too many names dependent on each other in this "
    "expression. Try breaking the expression down into simpler "
    "parts.\r\rError Code: PL-12",
    /* err_rowOutOfRange */
    "Relative row out of range",
    /* err_columnOutOfRange */
    "Relative column out of range",
    /* err_functionNoLongerExists */
    "Function no longer exists",
    /* err_badArgCount */
    "Wrong number of arguments",
    /* err_wrongType */
    "Wrong argument type",
    /* err_divideByZero */
    "Divide by zero",
    /* err_undefinedName */
    "Undefined name",
    /* err_circularRef */
    "Reference to circular dependency",
    /* err_circularDep */
    "Circular dependency",
    /* err_circularNameRef */
    "Reference to circular name dependency",
    /* err_numOutOfRange */
    "Number out of range",
    /* err_genErr */
    "Error",
    /* err_floatPosInfinity */
    "Positive infinity",
    /* err_floatNegInfinity */
    "Negative infinity",
    /* err_floatGenErr */
    "Computational error",
    /* err_tooManyDependencies */
    "There are too many cell references that depend on each other "
    "in this expression. Try breaking the expression down into "
    "simpler parts.\r\rError Code: PL-13",
};

#define NUM_ERROR_MESSAGES	(sizeof(errorMessages) / sizeof(errorMessages[0]))
#define ERR_FLOAT_POS_INFINITY	29	/* err_floatPosInfinity */

/* the text into the buffer, null-terminated; returns its length */
word _pascal ParserErrorMessage(byte error, char *buffer)
{
    const char *s;
    word len;

    EC_ERROR_IF(error > PSEE_FLOAT_GEN_ERR, ILLEGAL_ERROR_CODE);
    if (error >= PSEE_FLOAT_BASE)
	s = errorMessages[ERR_FLOAT_POS_INFINITY + error - PSEE_FLOAT_BASE];
    else if (error < NUM_ERROR_MESSAGES)
	s = errorMessages[error];
    else
	s = errorMessages[PSEE_GENERAL];
    len = LocalStringLength(s);
    memcpy(buffer, s, (size_t) len + 1);
    return len;
}
