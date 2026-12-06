/*
 * parseFormat.c -- after parseFormat.asm: parser tokens back into text,
 * and cell, range, row and column references as text.  FP_nChars counts
 * the characters left; what does not fit is left out (a string as a
 * whole), the final null is always written.
 *
 * Port32: the entries have the interface of their C stubs
 * (ParserFormatExpression, ParserFormatColumnReference); those that had
 * none get one in CInclude/parse.h.  The callbacks CT_FORMAT_FUNCTION
 * and CT_FORMAT_NAME both return the characters written in numWritten
 * and the end of the text in resultPtr (the asm took the characters left
 * from a function's callback, the written ones from a name's).
 */
#include "parseInt.h"

/* the state of a formatting: the parameters and the output (es:di) */
typedef struct {
    FormatParameters	*FS_fp;
    char		*FS_out;
} FormatState;

static void FormatWriteString(FormatState *fs, const char *s, word n)
{
    if (fs->FS_fp->FP_nChars < n) {
	fs->FS_fp->FP_nChars = 0;
	return;
    }
    fs->FS_fp->FP_nChars = (word) (fs->FS_fp->FP_nChars - n);
    memcpy(fs->FS_out, s, n);
    fs->FS_out += n;
}

static void FormatWriteChar(FormatState *fs, char c)
{
    if (!fs->FS_fp->FP_nChars)
	return;
    fs->FS_fp->FP_nChars--;
    *fs->FS_out++ = c;
}

static void FormatEndOfExpression(FormatState *fs)
{
    *fs->FS_out++ = 0;
}

/* a column as letters: 1 = A, 26 = Z, 27 = AA (n > 0) */
static void FormatColumnRef(FormatState *fs, word n)
{
    byte digits[8];
    word count = 0, d;

    while (n) {
	d = (word) (n % 26);
	n = (word) (n / 26);
	if (!d) {
	    d = 26;
	    if (n)
		n--;
	}
	digits[count++] = (byte) d;
    }
    while (count)
	FormatWriteChar(fs, (char) ('A' - 1 + digits[--count]));
}

/* a number in decimal */
static void FormatBase10Number(FormatState *fs, word n)
{
    byte digits[8];
    word count = 0;

    while (n >= 10) {
	digits[count++] = (byte) (n % 10);
	n = (word) (n / 10);
    }
    if (n || !count)
	digits[count++] = (byte) n;
    while (count)
	FormatWriteChar(fs, (char) ('0' + digits[--count]));
}

/* the value of a row or column of a reference (15 bits, signed) */
static sword RefValue(word rc)
{
    return (sword) ((word) ((rc & CRC_VALUE) << 1)) >> 1;
}

static void FormatNumber(FormatState *fs, const byte *data)
{
    char buf[MAX_CHARS_FOR_NORMAL_NUMBER + 1];
    FloatNum num;
    word n;

    ParseGetFloat(data, &num);
    n = FloatFloatToAscii_StdFormat(buf, &num,
				    FFAF_FROM_ADDR | FFAF_NO_TRAIL_ZEROS,
				    DECIMAL_PRECISION, DECIMAL_PRECISION - 1);
    FormatWriteString(fs, buf, n);
}

static void FormatString(FormatState *fs, const byte *data)
{
    FormatWriteChar(fs, '"');
    FormatWriteString(fs, (const char *) data + PARSER_TOKEN_STRING_SIZE,
		      ParseGetWord(data));
    FormatWriteChar(fs, '"');
}

/* TRUE: the reference is outside the sheet */
static Boolean CheckReferenceBounds(FormatState *fs, word row, word column)
{
    CommonParameters *cp = &fs->FS_fp->FP_common;
    word v;

    v = (word) RefValue(column);
    if (!(column & CRC_ABSOLUTE))
	v = (word) (v + cp->CP_column);
    if (v > cp->CP_maxColumn)
	return TRUE;
    v = (word) RefValue(row);
    if (!(row & CRC_ABSOLUTE))
	v = (word) (v + cp->CP_row);
    return v > cp->CP_maxRow;
}

static void FormatCellReference(FormatState *fs, const byte *data)
{
    CommonParameters *cp = &fs->FS_fp->FP_common;
    word row = ParseGetWord(data), column = ParseGetWord(data + 2), base;

    if (CheckReferenceBounds(fs, row, column)) {
	FormatWriteString(fs, "#REF#", 5);
	return;
    }
    base = cp->CP_column;
    if (column & CRC_ABSOLUTE) {
	FormatWriteChar(fs, '$');
	base = 0;
    }
    FormatColumnRef(fs, (word) (RefValue(column) + 1 + base));
    base = cp->CP_row;
    if (row & CRC_ABSOLUTE) {
	FormatWriteChar(fs, '$');
	base = 0;
    }
    FormatBase10Number(fs, (word) (RefValue(row) + 1 + base));
}

/* a function's name and its open parenthesis */
static void FormatFunction(FormatState *fs, const byte *data)
{
    FormatParameters *fp = fs->FS_fp;
    word id = ParseGetWord(data), i;
    C_CallbackStruct *cs;

    if (id >= FUNCTION_ID_FIRST_EXTERNAL_FUNCTION_BASE) {
	cs = ParseCallbackBegin(&fp->FP_common, CT_FORMAT_FUNCTION);
	cs->C_u.CT_ff.textPtr = fs->FS_out;
	cs->C_u.CT_ff.funcToken = id;
	cs->C_u.CT_ff.maxChars = fp->FP_nChars;
	ParseCallbackCall(&fp->FP_common);
	fs->FS_out = cs->C_u.CT_ff.resultPtr;
	fp->FP_nChars = (word) (fp->FP_nChars - cs->C_u.CT_ff.numWritten);
    } else {
	for (i = 0; i < NUM_FUNCTIONS && funcIDTable[i] != id; i++)
	    ;
	EC_ERROR_IF(i == NUM_FUNCTIONS, ILLEGAL_FUNCTION_INDEX);
	if (i < NUM_FUNCTIONS)
	    FormatWriteString(fs, funcTable[i] + 1, (byte) funcTable[i][0]);
    }
    FormatWriteChar(fs, '(');
}

static void FormatName(FormatState *fs, const byte *data)
{
    FormatParameters *fp = fs->FS_fp;
    C_CallbackStruct *cs;

    cs = ParseCallbackBegin(&fp->FP_common, CT_FORMAT_NAME);
    cs->C_u.CT_fn.textPtr = fs->FS_out;
    cs->C_u.CT_fn.nameToken = ParseGetWord(data);
    cs->C_u.CT_fn.maxChars = fp->FP_nChars;
    ParseCallbackCall(&fp->FP_common);
    fs->FS_out = cs->C_u.CT_fn.resultPtr;
    fp->FP_nChars = (word) (fp->FP_nChars - cs->C_u.CT_fn.numWritten);
}

/* ", " between arguments, not after the last */
static void FormatArgEnd(FormatState *fs, const byte *next)
{
    if (*next != PARSER_TOKEN_CLOSE_FUNCTION)
	FormatWriteString(fs, argEndString, 2);
}

static void FormatOperator(FormatState *fs, const byte *data)
{
    const char *s = opFormatTable[*data];

    FormatWriteString(fs, s + 1, (byte) s[0]);
}

/*
 * The tokens as text into textBuffer (FP_nChars characters and the
 * null); returns the number of characters.
 */
int _pascal ParserFormatExpression(byte *tokenBuffer, char *textBuffer,
				   CFormatStruct *formatParams)
{
    FormatParameters *fp = &formatParams->CF_parameters;
    ParseCallbackContext ctx;
    FormatState fs;
    byte *p = tokenBuffer, type;

    ParseCallbackSetup(&fp->FP_common, &ctx, formatParams->CF_callbackPtr,
		       &formatParams->CF_callbackStruct, fp);
    fs.FS_fp = fp;
    fs.FS_out = textBuffer;
    fp->FP_nChars--;
    do {
	type = *p++;
	EC_ERROR_IF(type > PARSER_TOKEN_OPERATOR,
		    FORMAT_ILLEGAL_PARSER_TOKEN_TYPE);
	switch (type) {
	case PARSER_TOKEN_NUMBER:
	    FormatNumber(&fs, p);
	    break;
	case PARSER_TOKEN_STRING:
	    FormatString(&fs, p);
	    break;
	case PARSER_TOKEN_CELL:
	    FormatCellReference(&fs, p);
	    break;
	case PARSER_TOKEN_END_OF_EXPRESSION:
	    FormatEndOfExpression(&fs);
	    break;
	case PARSER_TOKEN_OPEN_PAREN:
	    FormatWriteChar(&fs, '(');
	    break;
	case PARSER_TOKEN_CLOSE_PAREN:
	case PARSER_TOKEN_CLOSE_FUNCTION:
	    FormatWriteChar(&fs, ')');
	    break;
	case PARSER_TOKEN_NAME:
	    FormatName(&fs, p);
	    break;
	case PARSER_TOKEN_FUNCTION:
	    FormatFunction(&fs, p);
	    break;
	case PARSER_TOKEN_ARG_END:
	    FormatArgEnd(&fs, p);
	    break;
	case PARSER_TOKEN_OPERATOR:
	    FormatOperator(&fs, p);
	    break;
	}
	p += ParserTokenDataSize(p - 1);
    } while (type != PARSER_TOKEN_END_OF_EXPRESSION);
    fp->FP_common.CP_callback = NULL;
    return (int) (fs.FS_out - textBuffer - 1);
}

/* a parameter block of the asm's routines without one */
static void FormatInit(FormatState *fs, FormatParameters *fp, char *buf,
		       word size)
{
    memset(fp, 0, sizeof(*fp));
    fp->FP_nChars = size;
    fs->FS_fp = fp;
    fs->FS_out = buf;
}

/* a column number (0 = A) as text, bufferSize characters at most */
void _pascal ParserFormatColumnReference(word colNum, char *buffer,
					 word bufferSize)
{
    FormatParameters fp;
    FormatState fs;

    FormatInit(&fs, &fp, buffer, bufferSize);
    FormatColumnRef(&fs, (word) (colNum + 1));
    FormatEndOfExpression(&fs);
}

/* a row number (0 = 1) as text */
void _pascal ParserFormatRowReference(word rowNum, char *buffer,
				      word bufferSize)
{
    FormatParameters fp;
    FormatState fs;

    FormatInit(&fs, &fp, buffer, bufferSize);
    FormatBase10Number(&fs, (word) (rowNum + 1));
    FormatEndOfExpression(&fs);
}

/* a number as text */
void _pascal ParserFormatWordConstant(word value, char *buffer,
				      word bufferSize)
{
    FormatParameters fp;
    FormatState fs;

    FormatInit(&fs, &fp, buffer, bufferSize);
    FormatBase10Number(&fs, value);
    FormatEndOfExpression(&fs);
}

/* a cell as text (A1), MAX_CELL_REF_SIZE characters; returns the count */
word _pascal ParserFormatCellReference(word row, word column, char *buffer)
{
    FormatParameters fp;
    FormatState fs;

    FormatInit(&fs, &fp, buffer, MAX_CELL_REF_SIZE);
    FormatColumnRef(&fs, (word) (column + 1));
    FormatBase10Number(&fs, (word) (row + 1));
    FormatEndOfExpression(&fs);
    return (word) (fs.FS_out - buffer - 1);
}

/* a range as text (A1:B2); returns the count */
word _pascal ParserFormatRangeReference(word row1, word column1, word row2,
					word column2, char *buffer)
{
    word n = ParserFormatCellReference(row1, column1, buffer);

    buffer[n++] = ':';
    return (word) (n + ParserFormatCellReference(row2, column2, buffer + n));
}
