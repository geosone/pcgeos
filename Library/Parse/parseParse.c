/*
 * parseParse.c -- after parseParse.asm: the recursive descent parser of
 * the grammar (GRAMMAR), writing parser tokens as it goes
 * (parseWrite.c), then the names and functions resolved: built-in
 * functions by name, the rest through the callback (CT_FUNCTION_TO_TOKEN,
 * CT_CHECK_NAME_EXISTS, CT_CHECK_NAME_SPACE, CT_NAME_TO_TOKEN).
 *
 * Port32: ParserParseString is the asm routine and its C stub in one,
 * with the stub's interface (CInclude/parse.h).
 */
#include "parseInt.h"

static Boolean ParseFullExpression(ParseState *ps);

/* a token that starts an expression */
static Boolean IsExprStart(const ScannerToken *tok)
{
    switch (tok->ST_type) {
    case SCANNER_TOKEN_NUMBER:
    case SCANNER_TOKEN_STRING:
    case SCANNER_TOKEN_CELL:
    case SCANNER_TOKEN_IDENTIFIER:
    case SCANNER_TOKEN_OPEN_PAREN:
	return TRUE;
    }
    return FALSE;
}

/* after an operand: an operator and more, or nothing */
static Boolean ParseMoreExpression(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;

    if (ScannerLookAheadToken(ps))
	return TRUE;
    if (pp->PP_lookAheadToken.ST_type != SCANNER_TOKEN_OPERATOR)
	return FALSE;
    if (ScannerGetNextToken(ps))
	return TRUE;
    if (pp->PP_currentToken.ST_data.STD_operator.STOD_operatorID ==
	OP_PERCENT_MODULO) {
	/* a percent sign if no operand follows */
	if (ScannerLookAheadToken(ps))
	    return TRUE;
	if (!IsExprStart(&pp->PP_lookAheadToken)) {
	    if (WritePercentOp(ps))
		return TRUE;
	    return ParseMoreExpression(ps);
	}
    }
    if (WriteBinaryOp(ps))
	return TRUE;
    return ParseFullExpression(ps);
}

static Boolean ParseMoreArgs(ParseState *ps);

static Boolean ParseArgList(ParseState *ps)
{
    if (ParseFullExpression(ps) || WriteArgEnd(ps))
	return TRUE;
    return ParseMoreArgs(ps);
}

static Boolean ParseMoreArgs(ParseState *ps)
{
    if (ScannerLookAheadToken(ps))
	return TRUE;
    if (ps->PS_pp->PP_lookAheadToken.ST_type != SCANNER_TOKEN_LIST_SEPARATOR)
	return FALSE;
    if (ScannerGetNextToken(ps))
	return TRUE;
    return ParseArgList(ps);
}

/* ( [args] ) of a function */
static Boolean ParseFunctionArgs(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;

    if (ScannerGetNextToken(ps))
	return TRUE;
    if (pp->PP_currentToken.ST_type != SCANNER_TOKEN_OPEN_PAREN)
	return ParserReportError(ps, PSEE_EXPECTED_OPEN_PAREN);
    if (ScannerLookAheadToken(ps))
	return TRUE;
    if (pp->PP_lookAheadToken.ST_type != SCANNER_TOKEN_CLOSE_PAREN &&
	ParseArgList(ps))
	return TRUE;
    if (ScannerGetNextToken(ps))
	return TRUE;
    if (pp->PP_currentToken.ST_type != SCANNER_TOKEN_CLOSE_PAREN)
	return ParserReportError(ps, PSEE_EXPECTED_CLOSE_PAREN);
    return WriteCloseFunction(ps);
}

static Boolean ParseFullExpression(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;
    ScannerToken *tok = &pp->PP_currentToken;

    if (ScannerGetNextToken(ps))
	return TRUE;
    if (tok->ST_type == SCANNER_TOKEN_OPEN_PAREN) {
	if (WriteSingleToken(ps) || ParseFullExpression(ps) ||
	    ScannerGetNextToken(ps))
	    return TRUE;
	if (tok->ST_type != SCANNER_TOKEN_CLOSE_PAREN)
	    return ParserReportError(ps, PSEE_MISSING_CLOSE_PAREN);
	if (WriteSingleToken(ps))
	    return TRUE;
	return ParseMoreExpression(ps);
    }
    if (tok->ST_type == SCANNER_TOKEN_OPERATOR) {
	if (tok->ST_data.STD_operator.STOD_operatorID !=
	    OP_SUBTRACTION_NEGATION)
	    return ParserReportError(ps, PSEE_BAD_EXPRESSION);
	if (WriteNegationOp(ps))
	    return TRUE;
	return ParseFullExpression(ps);
    }
    if (tok->ST_type == SCANNER_TOKEN_IDENTIFIER) {
	if (ScannerLookAheadToken(ps))
	    return TRUE;
	if (pp->PP_lookAheadToken.ST_type == SCANNER_TOKEN_OPEN_PAREN) {
	    if (WriteFunctionCall(ps) || ParseFunctionArgs(ps))
		return TRUE;
	    return ParseMoreExpression(ps);
	}
    }
    if (!IsExprStart(tok))
	return ParserReportError(ps, PSEE_BAD_EXPRESSION);
    if (WriteSingleToken(ps))
	return TRUE;
    return ParseMoreExpression(ps);
}

/*
 * Each token up to the end, its type and a pointer to its data to the
 * callback; a callback's TRUE stops (and is returned).
 */
typedef Boolean ProcessTokenCallback(ParseState *ps, byte type, byte *data,
				     word *cx);

static Boolean ProcessTokenStream(ParseState *ps, ProcessTokenCallback *cb,
				  word *cx)
{
    byte *p = ps->PS_tokens;
    byte type;

    for (;;) {
	type = *p;
	EC_ERROR_IF(type > PARSER_TOKEN_OPERATOR, EVAL_ILLEGAL_PARSER_TOKEN);
	if (type == PARSER_TOKEN_END_OF_EXPRESSION)
	    return FALSE;
	if (cb(ps, type, p + 1, cx))
	    return TRUE;
	p += 1 + ParserTokenDataSize(p);
    }
}

/* count the names the application does not know yet */
static Boolean CountNamesCallback(ParseState *ps, byte type, byte *data,
				  word *cx)
{
    CommonParameters *cp = &ps->PS_pp->PP_common;
    C_CallbackStruct *cs;
    char *text;

    if (type != PARSER_TOKEN_NAME)
	return FALSE;
    text = ps->PS_pp->PP_textPtr + ParseGetWord(data);
    cs = ParseCallbackBegin(cp, CT_CHECK_NAME_EXISTS);
    cs->C_u.CT_cne.text = text;
    cs->C_u.CT_cne.length = FindIdentifierLength(text);
    ParseCallbackCall(cp);
    if (!CB_FLAG(cs->C_u.CT_cne.nameExists))
	(*cx)++;
    return FALSE;
}

/* is there room for n new names? */
static Boolean CheckNameSpace(ParseState *ps, word n)
{
    CommonParameters *cp = &ps->PS_pp->PP_common;
    C_CallbackStruct *cs = ParseCallbackBegin(cp, CT_CHECK_NAME_SPACE);

    cs->C_u.CT_cns.numToAllocate = n;
    ParseCallbackCall(cp);
    if (CB_FLAG(cs->C_u.CT_cns.errorOccurred) ||
	!CB_FLAG(cs->C_u.CT_cns.enoughSpace))
	return ParserReportError(ps, cs->C_u.CT_cns.error);
    return FALSE;
}

/*
 * A built-in function by name (TRUE, its ID in *id), or one of the
 * application (CT_FUNCTION_TO_TOKEN).
 */
static Boolean IsFunction(ParseState *ps, const char *text, word len,
			  word *id)
{
    ParserParameters *pp = ps->PS_pp;
    C_CallbackStruct *cs;
    word i, j;

    if (!(pp->PP_flags & PF_FUNCTIONS))
	return FALSE;
    if (len < 256)
	for (i = 0; i < NUM_FUNCTIONS; i++) {
	    if ((byte) funcTable[i][0] != len ||
		LocalCmpStringsNoCase(text, funcTable[i] + 1, len))
		continue;
	    *id = funcIDTable[i];
	    for (j = 0; j < NUM_DISPLAY_ONLY; j++)
		if (*id == displayOnlyTable[j]) {
		    pp->PP_flags |= PF_CONTAINS_DISPLAY_FUNC;
		    break;
		}
	    return TRUE;
	}
    cs = ParseCallbackBegin(&pp->PP_common, CT_FUNCTION_TO_TOKEN);
    cs->C_u.CT_ftt.text = (char *) text;
    cs->C_u.CT_ftt.length = len;
    ParseCallbackCall(&pp->PP_common);
    *id = cs->C_u.CT_ftt.funcID;
    return CB_FLAG(cs->C_u.CT_ftt.isFunctionName);
}

/* a function's or name's text offset becomes its ID or token */
static Boolean ResolveNameCallback(ParseState *ps, byte type, byte *data,
				   word *cx)
{
    ParserParameters *pp = ps->PS_pp;
    C_CallbackStruct *cs;
    word off, len, id;
    char *text;
    byte error;

    if (type != PARSER_TOKEN_NAME && type != PARSER_TOKEN_FUNCTION)
	return FALSE;
    off = ParseGetWord(data);
    text = pp->PP_textPtr + off;
    len = FindIdentifierLength(text);
    pp->PP_tokenStart = off;
    pp->PP_tokenEnd = (word) (off + len);
    if (type == PARSER_TOKEN_FUNCTION) {
	if (!IsFunction(ps, text, len, &id)) {
	    error = PSEE_ILLEGAL_TOKEN;
	    goto reportError;
	}
    } else {
	if (!(pp->PP_flags & PF_NAMES)) {
	    error = PSEE_ILLEGAL_TOKEN;
	    goto reportError;
	}
	cs = ParseCallbackBegin(&pp->PP_common, CT_NAME_TO_TOKEN);
	cs->C_u.CT_ntt.text = text;
	cs->C_u.CT_ntt.length = len;
	ParseCallbackCall(&pp->PP_common);
	id = cs->C_u.CT_ntt.nameID;
	if (CB_FLAG(cs->C_u.CT_ntt.errorOccurred)) {
	    error = cs->C_u.CT_ntt.error;
	    goto reportError;
	}
    }
    ParseSetWord(data, id);
    return FALSE;
reportError:
    ParserReportError(ps, error);
    *cx = error;
    return TRUE;
}

/*
 * Parse the text into tokens (PP_parserBufferSize bytes at most).
 * Returns 0, or -1 if there was an error: retval has the error (PP_error,
 * also left from a token that turned out to be another kind), the text
 * offsets of the token last scanned or resolved, and where the tokens
 * end.
 */
int _pascal ParserParseString(char *textBuffer, byte *tokenBuffer,
			      CParserStruct *parserParams,
			      CParserReturnStruct *retval)
{
    ParserParameters *pp = &parserParams->C_parameters;
    ParseCallbackContext ctx;
    ParseState ps;
    Boolean err;
    word n = 0, cx = 0;

    ParseCallbackSetup(&pp->PP_common, &ctx, parserParams->C_callbackPtr,
		       &parserParams->C_callbackStruct, pp);
    EC_ERROR_IF(pp->PP_common.CP_row > pp->PP_common.CP_maxRow,
		PARSER_CURRENT_ROW_BEYOND_MAX_ROW);
    EC_ERROR_IF(pp->PP_common.CP_column > pp->PP_common.CP_maxColumn,
		PARSER_CURRENT_COLUMN_BEYOND_MAX_COLUMN);
    PARSE_EC(ParseECCheckText(textBuffer));
    ps.PS_pp = pp;
    ps.PS_tokens = tokenBuffer;
    ps.PS_out = tokenBuffer;
    err = ScannerInit(&ps, textBuffer);
    if (!err)
	err = ParseFullExpression(&ps);
    if (!err)
	err = ScannerGetNextToken(&ps);
    if (!err && pp->PP_currentToken.ST_type !=
	SCANNER_TOKEN_END_OF_EXPRESSION)
	err = ParserReportError(&ps, PSEE_EXPECTED_END_OF_EXPRESSION);
    if (!err)
	err = WriteEndOfExpression(&ps);
    if (!err) {
	ProcessTokenStream(&ps, CountNamesCallback, &n);
	if (n)
	    err = CheckNameSpace(&ps, n);
	if (!err && ProcessTokenStream(&ps, ResolveNameCallback, &cx))
	    err = ParserReportError(&ps, (byte) cx);
    }
    retval->PRS_errorCode = pp->PP_error;
    retval->PRS_textOffsetStart = pp->PP_tokenStart;
    retval->PRS_textOffsetEnd = pp->PP_tokenEnd;
    retval->PRS_lastTokenPtr = ps.PS_out;
    pp->PP_common.CP_callback = NULL;
    return err ? -1 : 0;
}
