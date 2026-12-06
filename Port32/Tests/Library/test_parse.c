/*
 * test_parse.c -- the parse library (Library/Parse, parse.geo) in the C
 * kernel, each routine taken by its entry number (parse32.gp's), with
 * math.geo for the float stack and cell.geo for a spreadsheet's cells in
 * a VM file of the GEOS top directory PARSETOP next to the program:
 *   - formulas parsed, formatted back and evaluated: operators and their
 *     precedence, numbers, strings, comparisons, the functions of each
 *     kind (single argument, lists, fixed arguments, strings, logic,
 *     date and time), cell references and ranges through the callback
 *     (CT_DEREF_CELL) and RangeEnum, errors as results;
 *   - parse errors and their texts (ParserErrorMessage);
 *   - the functions for the UI (number, names, arguments, descriptions);
 *   - dependencies: an evaluation with EF_MAKE_DEPENDENCIES, the block
 *     (ParserForeachPrecedent), ParserAddDependencies and
 *     ParserRemoveDependencies on the cells' lists (CT_CREATE_CELL,
 *     CT_EMPTY_CELL), a list of 1100 entries split over two DB items,
 *     all of it in the DOS16 byte layout;
 *   - ParserForeachToken and ParserForeachReference.
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <dbase.h>
#include <cell.h>
#include <math.h>
#include <parse.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char parse_geode[];
extern const unsigned long parse_geode_size;
extern const unsigned char math_geode[];
extern const unsigned long math_geode_size;
extern const unsigned char ui_geode[];
extern const unsigned long ui_geode_size;
extern const unsigned char cell_geode[];
extern const unsigned long cell_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the entries (parse32.gp) */
enum {
    E_PARSESTRING, E_EVALEXPRESSION, E_FORMATEXPRESSION, E_ERRORMESSAGE,
    E_EVALPUSHARGUMENT, E_EVALPOPNARGS, E_EVALFOREACHARG,
    E_EVALPUSHNUMERICCONSTANT, E_EVALPUSHNUMERICCONSTANTWORD,
    E_EVALPUSHSTRINGCONSTANT, E_EVALPUSHCELLREFERENCE, E_EVALPUSHRANGE,
    E_EVALRANGEINTERSECTION, E_ADDDEPENDENCIES, E_ADDSINGLEDEPENDENCY,
    E_REMOVEDEPENDENCIES, E_FOREACHREFERENCEOLD, E_FOREACHTOKENOLD,
    E_FOREACHPRECEDENT, E_EVALPROPAGATEEVALERROR,
    E_FORMATCOLUMNREFERENCE, E_FORMATROWREFERENCE, E_FORMATWORDCONSTANT,
    E_GETNUMBEROFFUNCTIONS, E_GETFUNCTIONMONIKER,
    E_GETNUMBEROFFUNCTIONS_C, E_GETFUNCTIONMONIKER_C,
    E_FORMATCOLUMNREFERENCE_C, E_PARSESTRING_C, E_FORMATEXPRESSION_C,
    E_EVALEXPRESSION_C, E_FORMATCELLREFERENCE, E_FORMATRANGEREFERENCE,
    E_GETFUNCTIONARGS, E_GETFUNCTIONDESCRIPTION, E_GETFUNCTIONARGS_C,
    E_GETFUNCTIONDESCRIPTION_C, E_LOCALIZEFORMATS, E_FOREACHTOKEN,
    E_FOREACHREFERENCE
};

/* math.gp's */
enum { M_FLOATINIT = 0, M_FLOATEXIT = 1, M_FLOATDEPTH = 28,
       M_FLOATPOPNUMBER = 68, M_FLOATFLOATTODWORD = 89 };

/* cell.gp's */
enum { C_CELLREPLACE = 0, C_CELLGETDBITEM = 1, C_CELLLOCK = 2 };

static GeodeHandle lib, mathLib, cellLib;

static void *Entry(GeodeHandle g, word n)
{
    void *p = ProcGetLibraryEntry(g, n);

    CHECK(p != NULL);
    return p;
}

static int (*xParseString)(char *, byte *, CParserStruct *,
			   CParserReturnStruct *);
static int (*xEvalExpression)(byte *, byte *, byte *, word, CEvalStruct *);
static int (*xFormatExpression)(byte *, char *, CFormatStruct *);
static word (*xErrorMessage)(byte, char *);
static void (*xEvalPopNArgs)(EvalParameters *, word);
static Boolean (*xPushWord)(EvalParameters *, word);
static Boolean (*xPushString)(EvalParameters *, const char *, word);
static int (*xAddDependencies)(MemHandle, CDependencyStruct *);
static int (*xAddSingleDependency)(word, word, CDependencyStruct *);
static int (*xRemoveDependencies)(MemHandle, CDependencyStruct *);
static byte (*xForeachPrecedent)(MemHandle,
				 byte (*)(EvalStackArgumentType, byte *,
					  void *), void *);
static void (*xForeachToken)(byte *, void (*)(ParserTokenType, byte *,
					      void *), void *);
static void (*xForeachReference)(byte *, void (*)(ParserTokenType, byte *,
						  void *), void *);
static word (*xGetNumberOfFunctions)(FunctionType);
static word (*xGetFunctionMoniker)(FunctionID, FunctionType, char *);
static word (*xGetFunctionArgs)(FunctionID, FunctionType, char *);
static word (*xGetFunctionDescription)(FunctionID, FunctionType, char *);
static word (*xFormatCellReference)(word, word, char *);

static void (*xFloatInit)(word, FloatStackType);
static void (*xFloatExit)(void);
static word (*xFloatDepth)(void);
static sdword (*xFloatFloatToDword)(void);

static void (*xCellReplace)(CellFunctionParameters *, word, word,
			    const void *, word);
static DBGroupAndItem (*xCellGetDBItem)(CellFunctionParameters *, word,
					byte);

static CellFunctionParameters cfp;

#define MAX_ROW		8191
#define MAX_COLUMN	255

/* ------------------------------------------------------------------ */
/* the spreadsheet of the callback: A1 (row 0, column 0) is 101, B1 102,
 * A2 201 ...; row 9 (A10) a string */

static word CellValue(word row, word column)
{
    return (word) ((row + 1) * 100 + column + 1);
}

static int derefs, created, emptied;

static void _pascal Callback(C_CallbackStruct *cs)
{
    EvalParameters *ep = cs->C_params.CE_params;

    switch (cs->C_callbackType) {
    case CT_DEREF_CELL:
	derefs++;
	if (!(cs->C_u.CT_dc.derefFlags & DF_DONT_POP_ARGUMENT))
	    xEvalPopNArgs(ep, 1);
	if (cs->C_u.CT_dc.row == 9)
	    xPushString(ep, "text", 4);
	else
	    xPushWord(ep, CellValue(cs->C_u.CT_dc.row,
				    cs->C_u.CT_dc.column));
	break;
    case CT_CREATE_CELL: {
	byte data[8];

	created++;
	memset(data, 0, sizeof(data));
	xCellReplace(&cfp, cs->C_u.CT_cc.row, cs->C_u.CT_cc.column, data,
		     sizeof(data));
	break;
    }
    case CT_EMPTY_CELL:
	emptied++;
	break;
    case CT_FUNCTION_TO_TOKEN:
	cs->C_u.CT_ftt.isFunctionName = 0;
	break;
    case CT_NAME_TO_CELL:
	cs->C_u.CT_ntc.row = 0;
	cs->C_u.CT_ntc.column = 0;
	break;
    case CT_FUNCTION_TO_CELL:
	cs->C_u.CT_ftc.row = 0;
	break;
    default:
	printf("callback %d\n", (int) cs->C_callbackType);
	fails++;
	break;
    }
}

static void Common(CommonParameters *cp, word row, word column)
{
    memset(cp, 0, sizeof(*cp));
    cp->CP_row = row;
    cp->CP_column = column;
    cp->CP_maxRow = MAX_ROW;
    cp->CP_maxColumn = MAX_COLUMN;
    cp->CP_cellParams = &cfp;
}

/* the text into tokens: 0, or the error */
static int Parse(const char *text, byte *tokens)
{
    CParserStruct ps;
    CParserReturnStruct ret;
    char buf[256];

    memset(&ps, 0, sizeof(ps));
    Common(&ps.C_parameters.PP_common, 10, 5);
    ps.C_parameters.PP_parserBufferSize = 256;
    ps.C_parameters.PP_flags = PF_OPERATORS | PF_NUMBERS | PF_CELLS |
	PF_FUNCTIONS;
    ps.C_callbackPtr = Callback;
    strcpy(buf, text);
    if (xParseString(buf, tokens, &ps, &ret))
	return ret.PRS_errorCode ? ret.PRS_errorCode : 0xff;
    return 0;
}

/* the tokens as text */
static void Format(byte *tokens, char *text)
{
    CFormatStruct fs;

    memset(&fs, 0, sizeof(fs));
    Common(&fs.CF_parameters.FP_common, 10, 5);
    fs.CF_parameters.FP_nChars = 200;
    fs.CF_callbackPtr = Callback;
    xFormatExpression(tokens, text, &fs);
}

static byte scratch[1024], results[1024];

/* the tokens evaluated: 0 (results has the result), or the error */
static int Eval(byte *tokens, EvalFlags flags, MemHandle *dep)
{
    CEvalStruct es;
    int r;

    memset(&es, 0, sizeof(es));
    Common(&es.CE_parameters.EP_common, 10, 5);
    es.CE_parameters.EP_flags = flags;
    es.CE_callbackPtr = Callback;
    r = xEvalExpression(tokens, scratch, results, sizeof(scratch), &es);
    if (dep)
	*dep = es.CE_parameters.EP_depHandle;
    return r;
}

/* the formatter's spaces (around most operators, after the commas) out */
static void Unspace(char *s)
{
    char *d = s;

    for (; *s; s++)
	if (*s != ' ')
	    *d++ = *s;
    *d = 0;
}

/* a formula that gives a whole number; also formatted back as fmt (or
 * as the text, but for the spaces) */
static void Num(const char *text, sdword expect, const char *fmt)
{
    byte tokens[256];
    char back[256];
    word depth = xFloatDepth();
    sdword v;
    int r;

    r = Parse(text, tokens);
    CHECK(r == 0);
    if (r) {
	printf("  %s: parse error %d\n", text, r);
	return;
    }
    Format(tokens, back);
    if (!fmt)
	Unspace(back);
    if (strcmp(back, fmt ? fmt : text)) {
	fails++;
	printf("FAIL %s formatted as %s\n", text, back);
    }
    r = Eval(tokens, 0, NULL);
    if (r || !(results[0] & ESAT_NUMBER)) {
	fails++;
	printf("FAIL %s: error %d, type %02x (code %d)\n", text, r,
	       results[0], results[1]);
	if (xFloatDepth() > depth)
	    (void) xFloatFloatToDword();
	return;
    }
    v = xFloatFloatToDword();
    if (v != expect) {
	fails++;
	printf("FAIL %s = %ld, not %ld\n", text, (long) v, (long) expect);
    }
    CHECK(xFloatDepth() == depth);
}

/* a formula that gives a string */
static void Str(const char *text, const char *expect)
{
    byte tokens[256];
    word len;
    int r;

    r = Parse(text, tokens);
    CHECK(r == 0);
    if (r)
	return;
    r = Eval(tokens, 0, NULL);
    len = (word) (results[1] | (results[2] << 8));
    if (r || !(results[0] & ESAT_STRING) || len != strlen(expect) ||
	memcmp(results + 3, expect, len)) {
	fails++;
	printf("FAIL %s: error %d, type %02x, \"%.*s\" not \"%s\"\n", text,
	       r, results[0], (int) len, results + 3, expect);
    }
}

/* a formula whose result is an error */
static void Err(const char *text, byte code)
{
    byte tokens[256];
    word depth = xFloatDepth();
    int r;

    r = Parse(text, tokens);
    CHECK(r == 0);
    if (r)
	return;
    r = Eval(tokens, 0, NULL);
    if (r || results[0] != ESAT_ERROR || results[1] != code) {
	fails++;
	printf("FAIL %s: error %d, type %02x, code %d not %d\n", text, r,
	       results[0], results[1], code);
    }
    CHECK(xFloatDepth() == depth);
}

static void TestEval(void)
{
    /* operators */
    Num("1+2*3", 7, "1 + 2*3");
    Num("SUM(1,-2)", -1, "SUM(1, -2)");
    Num("1+2*3", 7, NULL);
    Num("(1+2)*3", 9, NULL);
    Num("2^10", 1024, NULL);
    Num("-5+2", -3, NULL);
    Num("7-2-1", 4, NULL);
    Num("100/4/5", 5, NULL);
    Num("50%*4", 2, NULL);
    Num("1<2", 1, NULL);
    Num("2<=1", 0, NULL);
    Num("3=3", 1, NULL);
    Num("3<>3", 0, NULL);
    Num("\"abc\"=\"ABC\"", 1, NULL);
    Num("\"abc\"<\"abd\"", 1, NULL);
    Num("LENGTH(\"ab\"&\"cde\")", 5, NULL);
    /* single arguments */
    Num("ABS(-12)", 12, NULL);
    Num("INT(7.9)", 7, NULL);
    Num("TRUNC(-7.9)", -7, NULL);
    Num("SQRT(144)", 12, NULL);
    Num("ROUND(DEGREES(PI()),0)", 180, NULL);
    Num("ROUND(EXP(LN(20)),6)", 20, NULL);
    Num("LOG(1000)", 3, NULL);
    /* lists */
    Num("SUM(1,2,3,4)", 10, NULL);
    Num("AVG(2,4,9)", 5, NULL);
    Num("MAX(3,9,2)", 9, NULL);
    Num("MIN(3,9,2)", 2, NULL);
    Num("PRODUCT(2,3,4)", 24, NULL);
    Num("VARP(2,4,4,4,5,5,7,9)", 4, NULL);
    Num("STDP(2,4,4,4,5,5,7,9)", 2, NULL);
    Num("VAR(1,2,3,4,5)*2", 5, NULL);
    /* fixed arguments */
    Num("IF(1>2,10,20)", 20, NULL);
    Num("IF(2>1,10,20)", 10, NULL);
    Num("CHOOSE(2,5,6,7,8)", 7, NULL);
    Num("MOD(17,5)", 2, NULL);
    Num("FACT(5)", 120, NULL);
    Num("ROUND(PMT(1000,0,4),0)", 250, NULL);
    Num("ROUND(FV(100,0.1,2),2)*100", 21000, NULL);
    Num("ROUND(PV(100,0,3),0)", 300, NULL);
    Num("SLN(1000,100,9)", 100, NULL);
    Num("SYD(1500,0,5,1)", 500, NULL);
    Num("DDB(1000,0,4,1)", 500, NULL);
    Num("DDB(1000,0,4,2)", 250, NULL);
    Num("ROUND(RATE(121,100,2),4)*100", 10, NULL);
    Num("ROUND(CTERM(0.1,121,100),4)", 2, NULL);
    Num("N(5)", 5, NULL);
    Num("TRUE()+TRUE()", 2, NULL);
    Num("AND(1,0)", 0, NULL);
    Num("OR(1,0)", 1, NULL);
    Num("ISNUMBER(4)", 1, NULL);
    Num("ISSTRING(4)", 0, NULL);
    Num("ISERR(NA())", 1, NULL);
    /* strings */
    Str("LEFT(\"hello\",2)", "he");
    Str("RIGHT(\"hello\",3)", "llo");
    Str("MID(\"hello\",1,3)", "ell");
    Str("UPPER(\"aBc\")", "ABC");
    Str("LOWER(\"aBc\")", "abc");
    Str("PROPER(\"hELLO wORLD\")", "Hello World");
    Str("REPEAT(\"ab\",3)", "ababab");
    Str("REPLACE(\"abcdef\",1,2,\"XY\")", "aXYdef");
    Str("TRIM(\"  a   b  \")", "a b");
    Str("CHAR(65)", "A");
    Str("\"a\"&\"b\"", "ab");
    Str("STRING(12.5,1)", "12.5");
    Num("CODE(\"A\")", 65, NULL);
    Num("FIND(\"lo\",\"hello\",0)", 3, NULL);
    Num("VALUE(\"42\")", 42, NULL);
    Num("EXACT(\"ab\",\"ab\")", 1, NULL);
    Num("EXACT(\"ab\",\"aB\")", 0, NULL);
    /* date and time */
    /* (the asm's comment said 32515; the math library counts 1900 as no
     * leap year) */
    Num("DATE(89,1,7)", 32514, NULL);
    Num("DAY(32514)", 7, NULL);
    Num("MONTH(32514)", 1, NULL);
    Num("YEAR(32514)", 1989, NULL);
    Num("WEEKDAY(32514)", 7, NULL);
    Num("HOUR(TIME(14,30,50))", 14, NULL);
    Num("MINUTE(TIME(14,30,50))", 30, NULL);
    Num("SECOND(TIME(14,30,50))", 50, NULL);
    /* cells and ranges */
    derefs = 0;
    Num("A1+B2", 101 + 202, NULL);
    CHECK(derefs == 2);
    Num("$A$1*2", 202, NULL);
    Num("SUM(A1:B2)", 101 + 102 + 201 + 202, NULL);
    Num("COUNT(A1:B2)", 4, NULL);
    Num("MAX(A1:B2,1000)", 1000, NULL);
    Num("AVG(A1:B2)*2", 606 / 2, NULL);
    Num("ROWS(A1:B3)", 3, NULL);
    Num("COLS(A1:B3)", 2, NULL);
    Num("INDEX(A1:B2,1,1)", 202, NULL);
    Num("VLOOKUP(201,A1:B2,1)", 202, NULL);
    Num("HLOOKUP(102,A1:B2,1)", 202, NULL);
    Num("SUM(A1:B2#A2:B3)", 201 + 202, NULL);
    Str("A10", "text");
    /* errors as results */
    Err("NA()", PSEE_NA);
    Err("ERR()", PSEE_GEN_ERR);
    Err("SQRT(-1)", PSEE_FLOAT_GEN_ERR);
    Err("1+\"a\"", PSEE_WRONG_TYPE);
    Err("SUM(1,NA())", PSEE_NA);
    Err("CHOOSE(9,1,2)", PSEE_GEN_ERR);
    Err("ABS(1,2)", PSEE_BAD_ARG_COUNT);
    Err("A10+1", PSEE_WRONG_TYPE);
}

/* ------------------------------------------------------------------ */

static void TestErrors(void)
{
    byte tokens[256];
    char msg[300];
    word len;

    CHECK(Parse("1+", tokens) != 0);
    CHECK(Parse("(1+2", tokens) == PSEE_MISSING_CLOSE_PAREN ||
	  Parse("(1+2", tokens) != 0);
    CHECK(Parse("\"abc", tokens) == PSEE_NO_CLOSE_QUOTE);
    CHECK(Parse("NOSUCHFUNC(1)", tokens) != 0);

    len = xErrorMessage(PSEE_BAD_ARG_COUNT, msg);
    CHECK(len == strlen(msg) && !strcmp(msg, "Wrong number of arguments"));
    len = xErrorMessage(PSEE_DIVIDE_BY_ZERO, msg);
    CHECK(!strcmp(msg, "Divide by zero"));
    /* the chunks' order, as the 16-bit library */
    xErrorMessage(PSEE_NA, msg);
    CHECK(!strcmp(msg, "Positive infinity"));
    xErrorMessage(PSEE_FLOAT_GEN_ERR, msg);
    CHECK(!strcmp(msg, "Computational error"));
    xErrorMessage(PSEE_BAD_NUMBER, msg);
    CHECK(!strncmp(msg, "The formula you have entered has a mistake.", 43) &&
	  strstr(msg, "errors.\r\rError Code: PL-01"));
}

static void TestFunctionInfo(void)
{
    char buf[300];
    word n, len, i, found = 0;

    n = xGetNumberOfFunctions(FT_ALL);
    CHECK(n == 99);
    CHECK(xGetNumberOfFunctions(FT_FINANCIAL) > 0 &&
	  xGetNumberOfFunctions(FT_FINANCIAL) < n);
    len = xGetFunctionMoniker(0, FT_ALL, buf);
    CHECK(len == 3 && !strcmp(buf, "ABS"));
    len = xGetFunctionArgs(0, FT_ALL, buf);
    CHECK(len == strlen(buf) && !strcmp(buf, "(value)"));
    for (i = 0; i < n; i++) {
	xGetFunctionMoniker(i, FT_ALL, buf);
	if (!strcmp(buf, "PMT")) {
	    found = 1;
	    xGetFunctionArgs(i, FT_ALL, buf);
	    CHECK(strchr(buf, ',') != NULL);
	    len = xGetFunctionDescription(i, FT_ALL, buf);
	    CHECK(len > 10 && len == strlen(buf));
	}
    }
    CHECK(found);
    len = xFormatCellReference(0, 0, buf);
    CHECK(len == 2 && !strcmp(buf, "A1"));
}

/* ------------------------------------------------------------------ */
/* dependencies */

static int nPrec, nRanges, nNames;

static byte _pascal PrecCallback(EvalStackArgumentType type, byte *data,
				 void *cb)
{
    (void) cb;
    nPrec++;
    if (type == ESAT_NAME)
	nNames++;
    else if (type & ESAT_RANGE)
	nRanges++;
    (void) data;
    return 0;
}

/* the entries of the cell's dependency list (all DB items of it) */
static int DepList(word row, word column, word *rows, byte *cols, int max,
		   int *blocks)
{
    DBGroupAndItem gi = xCellGetDBItem(&cfp, row, (byte) column);
    byte *p;
    int n = 0;
    word size, off;

    *blocks = 0;
    if (!gi)
	return -1;
    p = DBLockUngrouped(cfp.CFP_file, gi);
    gi = p[2] | (p[3] << 8) ? DBCombineGroupAndItem(p[2] | (p[3] << 8),
						   p[0] | (p[1] << 8)) : 0;
    DBUnlock(p);
    while (gi) {
	optr o;

	p = DBLockGetRefUngrouped(cfp.CFP_file, gi, &o);
	size = LMemGetChunkSize(o);
	(*blocks)++;
	for (off = 4; off < size; off += 3) {
	    if (n < max) {
		rows[n] = (word) (p[off] | (p[off + 1] << 8));
		cols[n] = p[off + 2];
	    }
	    n++;
	}
	gi = p[2] | (p[3] << 8) ? DBCombineGroupAndItem(p[2] | (p[3] << 8),
						       p[0] | (p[1] << 8)) : 0;
	DBUnlock(p);
    }
    return n;
}

static void DepParams(CDependencyStruct *ds, word row, word column)
{
    memset(ds, 0, sizeof(*ds));
    Common(&ds->DP_parameters.DP_common, row, column);
    ds->DP_callbackPtr = Callback;
}

static void TestDependencies(void)
{
    byte tokens[256];
    CDependencyStruct ds;
    MemHandle dep = 0;
    static word rows[1200];
    static byte cols[1200];
    int n, blocks, i, sorted;

    /* the precedents of a formula of the cell (10, 5) */
    CHECK(Parse("A1+SUM(B1:B2)*C3+ABS(A1)", tokens) == 0);
    CHECK(Eval(tokens, EF_MAKE_DEPENDENCIES, &dep) == 0);
    CHECK(dep != 0);
    if (!dep)
	return;
    nPrec = nRanges = nNames = 0;
    CHECK(xForeachPrecedent(dep, PrecCallback, NULL) == 0);
    CHECK(nPrec == 4 && nRanges == 4 && nNames == 0);

    /* into the lists of A1, B1, B2, C3 (C3 made by CT_CREATE_CELL) */
    created = 0;
    DepParams(&ds, 10, 5);
    CHECK(xAddDependencies(dep, &ds) == 0);
    CHECK(created == 1);
    n = DepList(0, 0, rows, cols, 10, &blocks);
    CHECK(n == 1 && blocks == 1 && rows[0] == 10 && cols[0] == 5);
    n = DepList(1, 1, rows, cols, 10, &blocks);
    CHECK(n == 1 && rows[0] == 10 && cols[0] == 5);
    n = DepList(2, 2, rows, cols, 10, &blocks);
    CHECK(n == 1);
    /* twice is once */
    CHECK(xAddDependencies(dep, &ds) == 0);
    n = DepList(0, 0, rows, cols, 10, &blocks);
    CHECK(n == 1);
    /* another dependent, sorted in */
    DepParams(&ds, 3, 7);
    CHECK(xAddSingleDependency(0, 0, &ds) == 0);
    DepParams(&ds, 10, 2);
    CHECK(xAddSingleDependency(0, 0, &ds) == 0);
    n = DepList(0, 0, rows, cols, 10, &blocks);
    CHECK(n == 3 && rows[0] == 3 && cols[0] == 7 && rows[1] == 10 &&
	  cols[1] == 2 && rows[2] == 10 && cols[2] == 5);

    /* out again: B1, B2, C3 empty; A1 keeps two */
    emptied = 0;
    DepParams(&ds, 10, 5);
    CHECK(xRemoveDependencies(dep, &ds) == 0);
    CHECK(emptied == 3);
    n = DepList(0, 0, rows, cols, 10, &blocks);
    CHECK(n == 2 && rows[0] == 3 && rows[1] == 10 && cols[1] == 2);
    n = DepList(0, 1, rows, cols, 10, &blocks);
    CHECK(n == 0 && blocks == 0);
    MemFree(dep);

    /* 1100 dependents of D4: the list split over two items */
    for (i = 1100; i > 0; i--) {
	DepParams(&ds, (word) (i * 3), (byte) (i & 0xff));
	CHECK(xAddSingleDependency(3, 3, &ds) == 0);
    }
    n = DepList(3, 3, rows, cols, 1200, &blocks);
    CHECK(n == 1100 && blocks == 2);
    for (sorted = 1, i = 0; i < n && i < 1200; i++)
	if (rows[i] != (word) ((i + 1) * 3) ||
	    cols[i] != (byte) ((i + 1) & 0xff))
	    sorted = 0;
    CHECK(sorted);
    /* and all removed, the last one empties the cell */
    emptied = 0;
    for (i = 1; i <= 1100; i++) {
	byte one[1 + 8];
	MemHandle mh;
	byte *b;

	/* a dependency block with D4 alone */
	mh = MemAlloc(2 + sizeof(one), HF_SWAPABLE, HAF_LOCK);
	b = MemDeref(mh);
	b[0] = 2 + sizeof(one);
	b[1] = 0;
	b[2] = ESAT_RANGE;
	b[3] = 3; b[4] = 0; b[5] = 3; b[6] = 0;
	b[7] = 3; b[8] = 0; b[9] = 3; b[10] = 0;
	MemUnlock(mh);
	DepParams(&ds, (word) (i * 3), (byte) (i & 0xff));
	CHECK(xRemoveDependencies(mh, &ds) == 0);
	MemFree(mh);
    }
    CHECK(emptied == 1);
    n = DepList(3, 3, rows, cols, 10, &blocks);
    CHECK(n == 0 && blocks == 0);
}

/* ------------------------------------------------------------------ */

static int nTokens, nRefs;

static void _pascal TokenCallback(ParserTokenType type, byte *data, void *cb)
{
    (void) type;
    (void) data;
    (*(int *) cb)++;
}

static void TestForeach(void)
{
    byte tokens[256];

    CHECK(Parse("A1+SUM(B1:B2,\"xy\")", tokens) == 0);
    nTokens = nRefs = 0;
    xForeachToken(tokens, TokenCallback, &nTokens);
    xForeachReference(tokens, TokenCallback, &nRefs);
    CHECK(nRefs == 3);
    CHECK(nTokens > nRefs + 4);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    VMFileHandle vm;
    word r, c;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "PARSETOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/parse.geo", parse_geode, parse_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    /* math.geo imports the ui library (its float format controller) */
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/cell.geo", cell_geode, cell_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("parse.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("parse.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    mathLib = GeodeUseLibrary("math.geo", 0, 0, &e);
    cellLib = GeodeUseLibrary("cell.geo", 0, 0, &e);
    CHECK(mathLib && cellLib);
    xParseString = Entry(lib, E_PARSESTRING);
    CHECK(xParseString == Entry(lib, E_PARSESTRING_C));
    xEvalExpression = Entry(lib, E_EVALEXPRESSION);
    xFormatExpression = Entry(lib, E_FORMATEXPRESSION);
    xErrorMessage = Entry(lib, E_ERRORMESSAGE);
    xEvalPopNArgs = Entry(lib, E_EVALPOPNARGS);
    xPushWord = Entry(lib, E_EVALPUSHNUMERICCONSTANTWORD);
    xPushString = Entry(lib, E_EVALPUSHSTRINGCONSTANT);
    xAddDependencies = Entry(lib, E_ADDDEPENDENCIES);
    xAddSingleDependency = Entry(lib, E_ADDSINGLEDEPENDENCY);
    xRemoveDependencies = Entry(lib, E_REMOVEDEPENDENCIES);
    xForeachPrecedent = Entry(lib, E_FOREACHPRECEDENT);
    xForeachToken = Entry(lib, E_FOREACHTOKEN);
    CHECK((void *) xForeachToken == Entry(lib, E_FOREACHTOKENOLD));
    xForeachReference = Entry(lib, E_FOREACHREFERENCE);
    xGetNumberOfFunctions = Entry(lib, E_GETNUMBEROFFUNCTIONS);
    xGetFunctionMoniker = Entry(lib, E_GETFUNCTIONMONIKER);
    xGetFunctionArgs = Entry(lib, E_GETFUNCTIONARGS);
    xGetFunctionDescription = Entry(lib, E_GETFUNCTIONDESCRIPTION);
    xFormatCellReference = Entry(lib, E_FORMATCELLREFERENCE);
    xFloatInit = Entry(mathLib, M_FLOATINIT);
    xFloatExit = Entry(mathLib, M_FLOATEXIT);
    xFloatDepth = Entry(mathLib, M_FLOATDEPTH);
    xFloatFloatToDword = Entry(mathLib, M_FLOATFLOATTODWORD);
    xCellReplace = Entry(cellLib, C_CELLREPLACE);
    xCellGetDBItem = Entry(cellLib, C_CELLGETDBITEM);

    xFloatInit(FP_DEFAULT_STACK_ELEMENTS, FLOAT_STACK_GROW);

    FileSetStandardPath(SP_TOP);
    FileDelete("PARSE.VM");
    vm = VMOpen("PARSE.VM", 0, VMO_CREATE_ONLY, 0);
    CHECK(vm != 0);
    cfp.CFP_file = vm;
    /* the cells A1:B3 and D4, empty but for the link to their lists */
    for (r = 0; r < 3; r++)
	for (c = 0; c < 2; c++) {
	    byte data[8];

	    memset(data, 0, sizeof(data));
	    xCellReplace(&cfp, r, c, data, sizeof(data));
	}
    {
	byte data[8];

	memset(data, 0, sizeof(data));
	xCellReplace(&cfp, 3, 3, data, sizeof(data));
    }

    TestEval();
    TestErrors();
    TestFunctionInfo();
    TestDependencies();
    TestForeach();

    CHECK(VMClose(vm, FALSE) == 0);
    xFloatExit();
    printf(fails ? "FAILED\n" : "all passed\n");
    return fails ? 1 : 0;
}
