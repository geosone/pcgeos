/*
 * parseEC.c -- after parseEC.asm: the error checks of the parameters
 * (EC builds).  The checks of segments and pointers are the kernel's in
 * the C kernel; the row and column of ParserParseString are checked
 * there.
 */
#include "parseInt.h"

#if ERROR_CHECK

/* the text to parse: no control characters but CR and TAB */
void ParseECCheckText(const char *text)
{
    byte c;

    while ((c = (byte) *text++) != 0)
	EC_ERROR_IF(c < ' ' && c != '\r' && c != '\t',
		    PARSER_TEXT_CONTAINS_ILLEGAL_CONTROL_CHARACTERS);
}

/* a callback is there */
void ParseECCheckEvalParameters(const CEvalStruct *es)
{
    EC_ERROR_IF(!es->CE_callbackPtr, PARSE_PASSED_OFFSET_PAST_END_OF_BLOCK);
}

#endif
