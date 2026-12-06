/*
 * parseScanner.c -- after parseScanner.asm: the scanner breaks the text
 * into ScannerTokens: numbers, strings, cell references, operators,
 * parentheses, list separators and identifiers.  PP_currentToken is the
 * token got last, PP_lookAheadToken the next one if PF_HAS_LOOKAHEAD.
 * PP_tokenStart and PP_tokenEnd are the token's offsets in the text.
 */
#include "parseInt.h"

static Boolean ScannerReportError(ParseState *ps, byte error)
{
    ps->PS_pp->PP_error = error;
    return TRUE;
}

/* (the asm's IsDigit, also on a char of the text) */
Boolean ScannerIsDigit(char c)
{
    return (byte) c >= '0' && (byte) c <= '9';
}

static Boolean IsBaseAlpha(char c)
{
    byte b = (byte) c;

    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

Boolean CheckDecimalPoint(char c)
{
    return c == decimalSep;
}

static Boolean CheckListSeparator(char c)
{
    return c == listSep;
}

static void SkipWhiteSpace(ParseState *ps)
{
    while (*ps->PS_text == ' ' || *ps->PS_text == C_CR ||
	   *ps->PS_text == C_TAB)
	ps->PS_text++;
}

static void SkipDigits(ParseState *ps)
{
    while (ScannerIsDigit(*ps->PS_text))
	ps->PS_text++;
}

Boolean ScannerInit(ParseState *ps, char *text)
{
    ps->PS_pp->PP_flags &= ~PF_HAS_LOOKAHEAD;
    ps->PS_pp->PP_textPtr = text;
    ps->PS_text = text;
    return FALSE;
}

/*
 * The length of the identifier at s: letters, digits and '_' (the asm
 * left si where it was).
 */
word FindIdentifierLength(const char *s)
{
    const char *p = s;

    for (;;) {
	if (*p == '_' || ScannerIsDigit(*p) ||
	    LocalIsAlpha((wchar) (byte) *p)) {
	    p++;
	    continue;
	}
	break;
    }
    return (word) (p - s);
}

/* a number: digits, the decimal point, digits, an exponent */
static Boolean ScanNumericConstant(ParseState *ps, ScannerToken *tok)
{
    char *start = ps->PS_text;

    SkipDigits(ps);
    if (CheckDecimalPoint(*ps->PS_text)) {
	ps->PS_text++;
	SkipDigits(ps);
    }
    SkipWhiteSpace(ps);
    if (*ps->PS_text == 'e' || *ps->PS_text == 'E') {
	ps->PS_text++;
	SkipWhiteSpace(ps);
	if (*ps->PS_text == '+' || *ps->PS_text == '-') {
	    ps->PS_text++;
	    SkipWhiteSpace(ps);
	}
	if (!ScannerIsDigit(*ps->PS_text))
	    return ScannerReportError(ps, PSEE_BAD_NUMBER);
	SkipDigits(ps);
    }
    tok->ST_type = SCANNER_TOKEN_NUMBER;
    if (FloatAsciiToFloat(FAF_STORE_NUMBER,
			  (word) (ps->PS_text - start), start,
			  &tok->ST_data.STD_number.STND_value))
	return ScannerReportError(ps, PSEE_BAD_NUMBER);
    return FALSE;
}

/* a string in quotes; a backslash escapes the next character */
static Boolean ScanStringConstant(ParseState *ps, ScannerToken *tok)
{
    ParserParameters *pp = ps->PS_pp;
    char *start;

    if (!(pp->PP_flags & (PF_OPERATORS | PF_FUNCTIONS)))
	return ScannerReportError(ps, PSEE_ILLEGAL_TOKEN);
    ps->PS_text++;
    tok->ST_type = SCANNER_TOKEN_STRING;
    tok->ST_data.STD_string.STSD_start =
	(word) (ps->PS_text - pp->PP_textPtr);
    start = ps->PS_text;
    for (;;) {
	if (!*ps->PS_text)
	    return ScannerReportError(ps, PSEE_NO_CLOSE_QUOTE);
	if (*ps->PS_text == C_BACKSLASH) {
	    ps->PS_text++;
	    if (!*ps->PS_text)
		return ScannerReportError(ps, PSEE_NO_CLOSE_QUOTE);
	} else if (*ps->PS_text == '"')
	    break;
	ps->PS_text++;
    }
    tok->ST_data.STD_string.STSD_length = (word) (ps->PS_text - start);
    ps->PS_text++;
    return FALSE;
}

/*
 * A cell reference: [$]column letters (up to 3) [$]row digits (up to 5).
 * Relative parts become the distance from CP_row/CP_column.
 */
static Boolean ScanCellReference(ParseState *ps, ScannerToken *tok)
{
    ParserParameters *pp = ps->PS_pp;
    CellReference *cr = &tok->ST_data.STD_cell.STCD_cellRef;
    word v, n;

    if (!(pp->PP_flags & PF_CELLS))
	return ScannerReportError(ps, PSEE_ILLEGAL_TOKEN);
    tok->ST_type = SCANNER_TOKEN_CELL;
    cr->CR_column = 0;
    cr->CR_row = 0;
    if (*ps->PS_text == '$') {
	cr->CR_column |= CRC_ABSOLUTE;
	ps->PS_text++;
    }
    for (v = 0, n = 0; n < 3 && IsBaseAlpha(*ps->PS_text); n++) {
	byte c = (byte) *ps->PS_text;

	v = (word) (v * 26);
	if (c >= 'a')
	    c = (byte) (c - ('a' - 'A'));
	v = (word) (v + (c - 'A' + 1));
	ps->PS_text++;
    }
    if (!n)
	return ScannerReportError(ps, PSEE_BAD_CELL_REFERENCE);
    v--;
    if (v > pp->PP_common.CP_maxColumn)
	return ScannerReportError(ps, PSEE_COLUMN_TOO_LARGE);
    cr->CR_column |= v;
    if (*ps->PS_text == '$') {
	cr->CR_row |= CRC_ABSOLUTE;
	ps->PS_text++;
    }
    for (v = 0, n = 0; n < 5 && ScannerIsDigit(*ps->PS_text); n++) {
	v = (word) (v * 10 + (byte) (*ps->PS_text - '0'));
	ps->PS_text++;
    }
    if (!n || !v)
	return ScannerReportError(ps, PSEE_BAD_CELL_REFERENCE);
    v--;
    if (v > pp->PP_common.CP_maxRow)
	return ScannerReportError(ps, PSEE_ROW_TOO_LARGE);
    cr->CR_row |= v;
    if (!(cr->CR_column & CRC_ABSOLUTE))
	cr->CR_column = (word) ((cr->CR_column & ~CRC_VALUE) |
				((cr->CR_column - pp->PP_common.CP_column) &
				 CRC_VALUE));
    if (!(cr->CR_row & CRC_ABSOLUTE))
	cr->CR_row = (word) ((cr->CR_row & ~CRC_VALUE) |
			     ((cr->CR_row - pp->PP_common.CP_row) &
			      CRC_VALUE));
    return FALSE;
}

/* ':' or '..' (more periods are skipped) */
static Boolean ScanRangeSeparator(ParseState *ps, ScannerToken *tok, char c)
{
    if (!(ps->PS_pp->PP_flags & PF_CELLS))
	return ScannerReportError(ps, PSEE_ILLEGAL_TOKEN);
    ps->PS_text++;
    if (c != ':')
	while (*ps->PS_text == '.')
	    ps->PS_text++;
    tok->ST_type = SCANNER_TOKEN_OPERATOR;
    tok->ST_data.STD_operator.STOD_operatorID = OP_RANGE_SEPARATOR;
    return FALSE;
}

static Boolean ScanParserRangeIntersection(ParseState *ps, ScannerToken *tok)
{
    if (!(ps->PS_pp->PP_flags & PF_CELLS))
	return ScannerReportError(ps, PSEE_ILLEGAL_TOKEN);
    ps->PS_text++;
    tok->ST_type = SCANNER_TOKEN_OPERATOR;
    tok->ST_data.STD_operator.STOD_operatorID = OP_RANGE_INTERSECTION;
    return FALSE;
}

static Boolean ScanIdentifier(ParseState *ps, ScannerToken *tok)
{
    word len = FindIdentifierLength(ps->PS_text);

    if (!len)
	return ScannerReportError(ps, PSEE_ILLEGAL_TOKEN);
    tok->ST_type = SCANNER_TOKEN_IDENTIFIER;
    tok->ST_data.STD_identifier.STID_start =
	(word) (ps->PS_text - ps->PS_pp->PP_textPtr);
    ps->PS_text += len;
    return FALSE;
}

/* an operator (TRUE: it is one) */
static Boolean IsOperator(ParseState *ps, ScannerToken *tok)
{
    word i;

    if (!(ps->PS_pp->PP_flags & PF_OPERATORS))
	return FALSE;
    for (i = 0; i < NUM_OPERATOR2; i++)
	if (ps->PS_text[0] == operator2Table[2 * i] &&
	    ps->PS_text[1] == operator2Table[2 * i + 1]) {
	    ps->PS_text += 2;
	    tok->ST_type = SCANNER_TOKEN_OPERATOR;
	    tok->ST_data.STD_operator.STOD_operatorID = operator2IDTable[i];
	    return TRUE;
	}
    for (i = 0; i < NUM_OPERATORS; i++)
	if (ps->PS_text[0] == operatorTable[i]) {
	    ps->PS_text++;
	    tok->ST_type = SCANNER_TOKEN_OPERATOR;
	    tok->ST_data.STD_operator.STOD_operatorID = operatorIDTable[i];
	    return TRUE;
	}
    return FALSE;
}

/* parentheses and the list separator (TRUE: one of them) */
static Boolean IsOther(ParseState *ps, ScannerToken *tok, char c)
{
    ScannerTokenType t;

    if (c == '(')
	t = SCANNER_TOKEN_OPEN_PAREN;
    else if (c == ')')
	t = SCANNER_TOKEN_CLOSE_PAREN;
    else if (CheckListSeparator(c))
	t = SCANNER_TOKEN_LIST_SEPARATOR;
    else
	return FALSE;
    tok->ST_type = t;
    ps->PS_text++;
    return TRUE;
}

/* the next token of the text into tok */
static Boolean ScanToken(ParseState *ps, ScannerToken *tok)
{
    ParserParameters *pp = ps->PS_pp;
    Boolean err = FALSE;
    char c, *save;

    SkipWhiteSpace(ps);
    pp->PP_tokenStart = (word) (ps->PS_text - pp->PP_textPtr);
    c = *ps->PS_text;
    if (!c)
	tok->ST_type = SCANNER_TOKEN_END_OF_EXPRESSION;
    else if (c == '#')
	err = ScanParserRangeIntersection(ps, tok);
    else if (c == ':' || (c == '.' && ps->PS_text[1] == '.'))
	err = ScanRangeSeparator(ps, tok, c);
    else if ((CheckDecimalPoint(c) && ScannerIsDigit(ps->PS_text[1])) ||
	     ScannerIsDigit(c))
	err = ScanNumericConstant(ps, tok);
    else if (c == '"')
	err = ScanStringConstant(ps, tok);
    else if (IsOperator(ps, tok) || IsOther(ps, tok, c))
	err = FALSE;
    else {
	if (pp->PP_flags & PF_CELLS) {
	    save = ps->PS_text;
	    if (!ScanCellReference(ps, tok))
		goto done;
	    ps->PS_text = save;	/* not a cell: maybe an identifier */
	}
	err = ScanIdentifier(ps, tok);
    }
done:
    pp->PP_tokenEnd = (word) (ps->PS_text - pp->PP_textPtr);
    return err;
}

/* the next token into PP_currentToken */
Boolean ScannerGetNextToken(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;

    if (pp->PP_flags & PF_HAS_LOOKAHEAD) {
	pp->PP_flags &= ~PF_HAS_LOOKAHEAD;
	pp->PP_currentToken = pp->PP_lookAheadToken;
	return FALSE;
    }
    return ScanToken(ps, &pp->PP_currentToken);
}

/* the next token into PP_lookAheadToken (scanned once) */
Boolean ScannerLookAheadToken(ParseState *ps)
{
    ParserParameters *pp = ps->PS_pp;

    if (pp->PP_flags & PF_HAS_LOOKAHEAD)
	return FALSE;
    pp->PP_flags |= PF_HAS_LOOKAHEAD;
    return ScanToken(ps, &pp->PP_lookAheadToken);
}
