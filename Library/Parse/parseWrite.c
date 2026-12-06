/*
 * parseWrite.c -- after parseWrite.asm: writing the parser tokens.  A
 * token is its type byte and the data of that type (parserTokenSizeTable),
 * a string token its length and the characters; PP_parserBufferSize
 * counts down the room left.  Scanner tokens 0..6 become parser tokens
 * of the same numbers (an identifier a name, its text offset the data
 * until ResolveNameReferences).
 */
#include "parseInt.h"

Boolean ParserReportError(ParseState *ps, byte error)
{
    ps->PS_pp->PP_error = error;
    return TRUE;
}

/*
 * The type byte of a token; returns TRUE (an error) if there is no room,
 * else the size of its data in *size.
 */
static Boolean AllocateParserToken(ParseState *ps, byte type, word *size)
{
    ParserParameters *pp = ps->PS_pp;
    word s = parserTokenSizeTable[type];

    pp->PP_parserBufferSize = (word) (pp->PP_parserBufferSize - s);
    if ((sword) pp->PP_parserBufferSize < 0)
	return ParserReportError(ps, PSEE_TOO_MANY_TOKENS);
    pp->PP_parserBufferSize--;
    if ((sword) pp->PP_parserBufferSize < 0)
	return ParserReportError(ps, PSEE_TOO_MANY_TOKENS);
    *ps->PS_out++ = type;
    *size = s;
    return FALSE;
}

static Boolean WriteOperator(ParseState *ps, OperatorType op)
{
    word size;

    if (AllocateParserToken(ps, PARSER_TOKEN_OPERATOR, &size))
	return TRUE;
    *ps->PS_out = op;
    ps->PS_out += size;
    return FALSE;
}

Boolean WriteNegationOp(ParseState *ps)
{
    return WriteOperator(ps, OP_NEGATION);
}

Boolean WritePercentOp(ParseState *ps)
{
    return WriteOperator(ps, OP_PERCENT);
}

/* a binary operator: % and - as modulo and subtraction */
Boolean WriteBinaryOp(ParseState *ps)
{
    OperatorType op =
	ps->PS_pp->PP_currentToken.ST_data.STD_operator.STOD_operatorID;

    if (op == OP_PERCENT_MODULO)
	op = OP_MODULO;
    else if (op == OP_SUBTRACTION_NEGATION)
	op = OP_SUBTRACTION;
    return WriteOperator(ps, op);
}

/* a function: its text offset until the name is resolved */
Boolean WriteFunctionCall(ParseState *ps)
{
    word size;

    if (AllocateParserToken(ps, PARSER_TOKEN_FUNCTION, &size))
	return TRUE;
    ParseSetWord(ps->PS_out,
	ps->PS_pp->PP_currentToken.ST_data.STD_identifier.STID_start);
    ps->PS_out += size;
    return FALSE;
}

Boolean WriteCloseFunction(ParseState *ps)
{
    word size;

    return AllocateParserToken(ps, PARSER_TOKEN_CLOSE_FUNCTION, &size);
}

Boolean WriteArgEnd(ParseState *ps)
{
    word size;

    return AllocateParserToken(ps, PARSER_TOKEN_ARG_END, &size);
}

Boolean WriteEndOfExpression(ParseState *ps)
{
    word size;

    return AllocateParserToken(ps, PARSER_TOKEN_END_OF_EXPRESSION, &size);
}

/* a string: the length, then the characters as in the text */
static Boolean WriteString(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;
    word size, len = pp->PP_currentToken.ST_data.STD_string.STSD_length;

    if (AllocateParserToken(ps, PARSER_TOKEN_STRING, &size))
	return TRUE;
    ParseSetWord(ps->PS_out, len);
    ps->PS_out += size;
    pp->PP_parserBufferSize = (word) (pp->PP_parserBufferSize - len);
    if ((sword) pp->PP_parserBufferSize < 0)
	return ParserReportError(ps, PSEE_TOO_MANY_TOKENS);
    memcpy(ps->PS_out, pp->PP_textPtr +
	   pp->PP_currentToken.ST_data.STD_string.STSD_start, len);
    ps->PS_out += len;
    return FALSE;
}

/* the current token as it is (a unary minus as negation) */
Boolean WriteSingleToken(ParseState *ps)
{
    ScannerToken *tok = &ps->PS_pp->PP_currentToken;
    word size;

    if (tok->ST_type == SCANNER_TOKEN_STRING)
	return WriteString(ps);
    if (tok->ST_type == SCANNER_TOKEN_OPERATOR)
	return WriteNegationOp(ps);
    if (AllocateParserToken(ps, tok->ST_type, &size))
	return TRUE;
    switch (tok->ST_type) {
    case SCANNER_TOKEN_NUMBER:
	ParseSetFloat(ps->PS_out, &tok->ST_data.STD_number.STND_value);
	break;
    case SCANNER_TOKEN_CELL:
	ParseSetWord(ps->PS_out, tok->ST_data.STD_cell.STCD_cellRef.CR_row);
	ParseSetWord(ps->PS_out + 2,
		     tok->ST_data.STD_cell.STCD_cellRef.CR_column);
	break;
    case SCANNER_TOKEN_IDENTIFIER:
	ParseSetWord(ps->PS_out, tok->ST_data.STD_identifier.STID_start);
	break;
    }
    ps->PS_out += size;
    return FALSE;
}

/* the size of the data of the token whose type byte is at token */
word ParserTokenDataSize(const byte *token)
{
    word size = parserTokenSizeTable[token[0]];

    if (token[0] == PARSER_TOKEN_STRING)
	size = (word) (size + ParseGetWord(token + 1));
    return size;
}
