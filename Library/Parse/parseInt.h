/*
 * parseInt.h -- what the files of the parse library share: the tables of
 * parseVariables, the fatal errors of parseConstants.def, the state of a
 * parse and the routines one file calls in another (the asm's near and
 * far routines of the library's resources).
 *
 * Port32: the asm kept the parameters in ss:bp, the text in ds:si and
 * the token buffer in es:di, and returned errors in the carry.  Here the
 * parameters are a pointer, the positions are in a ParseState, and a
 * routine that could fail returns TRUE for the carry.  The tokens, the
 * stacks of the evaluation and the dependency lists are bytes in the
 * DOS16 layout (packed, unaligned): they are read and written with the
 * Parse*Word accessors below.
 */
#ifndef PARSE_INT_H
#define PARSE_INT_H

#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <vm.h>
#include <dbase.h>
#include <ec.h>
#include <char.h>
#include <localize.h>
#include <math.h>
#include <cell.h>
#include <parse.h>
#include <string.h>

/* the kernel's character classes (GEOS character set), not ctype's */
#undef LocalIsAlpha
#undef LocalIsUpper
#undef LocalIsLower
#undef LocalIsSpace
#undef LocalIsPunct
#undef LocalIsPrint
extern Boolean LocalIsAlpha(wchar ch);
extern Boolean LocalIsUpper(wchar ch);
extern Boolean LocalIsLower(wchar ch);
extern Boolean LocalIsSpace(wchar ch);
extern Boolean LocalIsPunct(wchar ch);
extern Boolean LocalIsPrint(wchar ch);

/* ------------------------------------------------------------------ */
/* parseConstants.def: the fatal errors (from 0, in the .def's order) */
enum {
    PARSE_SEGMENT_HAS_NO_HANDLE,
    PARSE_SEGMENT_IN_UNLOCKED_BLOCK,
    PARSE_PASSED_OFFSET_PAST_END_OF_BLOCK,
    FORMAT_ILLEGAL_PARSER_TOKEN_TYPE,
    ILLEGAL_ERROR_CODE,
    EVAL_ILLEGAL_PARSER_TOKEN,
    EVAL_BAD_ARGUMENT_TYPE,
    EVAL_BAD_OPERATOR_TYPE,
    EVAL_NOT_ENOUGH_STACK_SPACE,
    EVAL_TOP_OF_OPSTACK_NOT_OPERATOR_OR_FUNCTION,
    EVAL_OPEN_PAREN_SHOULD_NOT_BE_ON_OPERATOR_STACK,
    EVAL_CANT_POP_ARGUMENT_TOP_OF_STACK,
    EVAL_CANT_POP_OPERATOR_TOP_OF_STACK,
    EVAL_CANT_POP_AND_EVAL_TOP_OF_STACK,
    EVAL_SUCCESSFUL_BUT_TOP_OF_STACK_NOT_FOUND,
    EVAL_UNEXPECTED_OPERATOR_TYPE,
    PARSER_CURRENT_ROW_BEYOND_MAX_ROW,
    PARSER_CURRENT_COLUMN_BEYOND_MAX_COLUMN,
    PARSER_TEXT_CONTAINS_ILLEGAL_CONTROL_CHARACTERS,
    EVAL_EXPECTED_A_RANGE_TO_EXTEND,
    EVAL_EXPECTED_A_RANGE_TO_EXTEND_WITH,
    DEPENDENCY_ERROR,
    CANT_REMOVE_DEPENDENCY_FROM_NON_EXISTENT_CELL,
    DEPENDENCY_LIST_ITEM_SHOULD_NOT_EXIST,
    DEPENDENCY_LIST_ITEM_MUST_EXIST,
    CELL_MUST_EXIST_TO_ADD_DEPENDENCY,
    EVAL_LEFT_TOO_MANY_ARGUMENTS,
    NESTING_LEVEL_SHOULD_BE_ZERO,
    ARG_COUNT_IS_VERY_UNREASONABLE,
    CELL_MUST_EXIST_TO_REMOVE_DEPENDENCY,
    ILLEGAL_TOKEN_TYPE_IN_DEPENDENCY_BLOCK,
    ILLEGAL_ARGUMENT_TO_GET_ARG_SIZE,
    ILLEGAL_DEPENDENCY_TYPE,
    FUNCTION_BAD_DATE,
    FUNCTION_BAD_TIME,
    BOOLEAN_FUNCTION_EXPECTED_A_NUMBER,
    FUNCTION_ASSERTION_FAILED,
    FUNCTION_BAD_FP_STACK_DEPTH,
    POINTER_SEGMENT_NOT_SAME_AS_STACK_FRAME,
    PARSE_STRING_SEGMENT_FAILED_ASSERTION,
    FORMAT_BUFFER_TOO_SMALL,
    ILLEGAL_FUNCTION_INDEX,
    PARSE_STRING_TOO_LONG,
    ODDSIZED_DBCS_STRING
};

/* ------------------------------------------------------------------ */
/* bytes in the DOS16 layout */

static inline word ParseGetWord(const void *p)
{
    const byte *b = (const byte *) p;

    return (word) (b[0] | (b[1] << 8));
}

static inline void ParseSetWord(void *p, word w)
{
    byte *b = (byte *) p;

    b[0] = (byte) w;
    b[1] = (byte) (w >> 8);
}

/* a FloatNum in the DOS16 layout (5 words) */
static inline void ParseGetFloat(const void *p, FloatNum *f)
{
    const byte *b = (const byte *) p;

    f->F_mantissa_wd0 = ParseGetWord(b);
    f->F_mantissa_wd1 = ParseGetWord(b + 2);
    f->F_mantissa_wd2 = ParseGetWord(b + 4);
    f->F_mantissa_wd3 = ParseGetWord(b + 6);
    f->F_exponent = ParseGetWord(b + 8);
}

static inline void ParseSetFloat(void *p, const FloatNum *f)
{
    byte *b = (byte *) p;

    ParseSetWord(b, f->F_mantissa_wd0);
    ParseSetWord(b + 2, f->F_mantissa_wd1);
    ParseSetWord(b + 4, f->F_mantissa_wd2);
    ParseSetWord(b + 6, f->F_mantissa_wd3);
    ParseSetWord(b + 8, f->F_exponent);
}

/* (parse.def; parse.h has no such constant) */
#define MAX_CELL_REF_SIZE	(5 + 5 + 1)

/* the sizes of the data of the parser tokens (parse.def) */
#define PARSER_TOKEN_NUMBER_SIZE	10	/* FloatNum */
#define PARSER_TOKEN_STRING_SIZE	2	/* the length, chars follow */
#define PARSER_TOKEN_CELL_SIZE		4	/* CellReference */
#define PARSER_TOKEN_NAME_SIZE		2
#define PARSER_TOKEN_FUNCTION_SIZE	2
#define PARSER_TOKEN_OPERATOR_SIZE	1

/* ------------------------------------------------------------------ */
/* parseVariables.c */
#define NUM_OPERATOR2	3
extern const OperatorType operator2IDTable[NUM_OPERATOR2];
extern const char operator2Table[NUM_OPERATOR2 * 2];
#define NUM_OPERATORS	14
extern const OperatorType operatorIDTable[NUM_OPERATORS];
extern const char operatorTable[NUM_OPERATORS];
#define NUM_FUNCTIONS	99
extern const word funcIDTable[NUM_FUNCTIONS];
extern const char *const funcTable[NUM_FUNCTIONS];	/* count byte, name */
#define NUM_DISPLAY_ONLY	3
extern const word displayOnlyTable[NUM_DISPLAY_ONLY];
extern const byte parserTokenSizeTable[PARSER_TOKEN_OPERATOR + 1];
extern const char *const opFormatTable[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1];
extern const byte opPrecedenceTable[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1];
extern char decimalSep, listSep;
extern char argEndString[2];

/* ------------------------------------------------------------------ */
/*
 * The callback (Port32).  The asm called CP_callback, a far routine with
 * the CallbackType in al and the data in registers; the C stubs of
 * parseC.asm turned that into a C_CallbackStruct for the C callback of
 * the C structures (CParserStruct...).  Here every entry takes the C
 * structure, and points CP_callback to a ParseCallbackContext on its
 * stack for the time of the call.
 */
typedef struct {
    PCB(void, PCC_callback, (C_CallbackStruct *));
    C_CallbackStruct	*PCC_struct;
} ParseCallbackContext;

/* a flag byte of the callback structures as the asm read it (sal al, 1) */
#define CB_FLAG(b)	(((b) & 0x80) != 0)

/* the structure of the callback, its type set */
C_CallbackStruct *ParseCallbackBegin(CommonParameters *cp, CallbackType type);
/* call the callback with it */
void ParseCallbackCall(CommonParameters *cp);
/* set up an entry's context: the asm's C stubs */
void ParseCallbackSetup(CommonParameters *cp, ParseCallbackContext *ctx,
			PCB(void, cb, (C_CallbackStruct *)),
			C_CallbackStruct *cs, void *params);

/* parseDepend.c */
byte *ParserPointToNextToken(ParserTokenType type, byte *p);

/* parseEC.c */
#if ERROR_CHECK
void ParseECCheckText(const char *text);
void ParseECCheckEvalParameters(const CEvalStruct *es);
#define PARSE_EC(x)	x
#else
#define PARSE_EC(x)
#endif

/* ------------------------------------------------------------------ */
/* the scanner and parser (parseScanner.c, parseParse.c, parseWrite.c) */

typedef struct {
    ParserParameters	*PS_pp;
    char		*PS_text;	/* the scanner's position (ds:si) */
    byte		*PS_tokens;	/* where the tokens start (es:dx) */
    byte		*PS_out;	/* where the next one goes (es:di) */
} ParseState;

Boolean ScannerInit(ParseState *ps, char *text);
Boolean ScannerGetNextToken(ParseState *ps);
Boolean ScannerLookAheadToken(ParseState *ps);
word FindIdentifierLength(const char *s);
Boolean ScannerIsDigit(char c);
Boolean CheckDecimalPoint(char c);

Boolean ParserReportError(ParseState *ps, byte error);
Boolean WriteNegationOp(ParseState *ps);
Boolean WriteFunctionCall(ParseState *ps);
Boolean WriteSingleToken(ParseState *ps);
Boolean WritePercentOp(ParseState *ps);
Boolean WriteBinaryOp(ParseState *ps);
Boolean WriteCloseFunction(ParseState *ps);
Boolean WriteArgEnd(ParseState *ps);
Boolean WriteEndOfExpression(ParseState *ps);

/* the size of a token's data (not its type byte) */
word ParserTokenDataSize(const byte *token);

/* ------------------------------------------------------------------ */
/*
 * The stacks of the evaluation (parse.def), bytes in the DOS16 layout.
 * An OperatorStackElement is its type and 4 bytes of data (the operator,
 * or the function's ID and argument count); an ArgumentStackElement its
 * type and the data of the type (GetArgumentSize), a string's characters
 * and null after its length.
 */
#define OSE_SIZE		5
#define OSE_TYPE(p)		((p)[0])
#define OSE_OP(p)		((p)[1])		/* EOD_opType */
#define OSE_FUNCTION_ID(p)	ParseGetWord((p) + 1)	/* EFD_functionID */
#define OSE_NARGS(p)		ParseGetWord((p) + 3)	/* EFD_nArgs */

#define ASE_TYPE(p)		((p)[0])
#define ASE_DATA(p)		((p) + 1)
#define ASE_ERROR(p)		((p)[1])		/* EED_errorCode */
#define ASE_STRING_LENGTH(p)	ParseGetWord((p) + 1)	/* ESD_length */
#define ASE_STRING(p)		((char *) (p) + 3)

#define EVAL_ERROR_DATA_SIZE	1
#define EVAL_RANGE_DATA_SIZE	8
#define EVAL_STRING_DATA_SIZE	2

/* SBCS: (MAX_STRING_LENGTH + 1 + 1) / 2 * 2 */
#define MAX_STRING_LENGTH_BUF_SIZE	((MAX_STRING_LENGTH + 1 + 1) / 2 * 2)

static inline void ParseGetRange(const byte *p, EvalRangeData *r)
{
    r->ERD_firstCell.CR_row = ParseGetWord(p);
    r->ERD_firstCell.CR_column = ParseGetWord(p + 2);
    r->ERD_lastCell.CR_row = ParseGetWord(p + 4);
    r->ERD_lastCell.CR_column = ParseGetWord(p + 6);
}

static inline void ParseSetRange(byte *p, const EvalRangeData *r)
{
    ParseSetWord(p, r->ERD_firstCell.CR_row);
    ParseSetWord(p + 2, r->ERD_firstCell.CR_column);
    ParseSetWord(p + 4, r->ERD_lastCell.CR_row);
    ParseSetWord(p + 6, r->ERD_lastCell.CR_column);
}

/* the error of a routine: in EP_error, TRUE for the carry */
static inline Boolean EvalError(EvalParameters *ep, byte error)
{
    ep->EP_error = error;
    return TRUE;
}

/* parseEval.c */
word GetArgumentSize(EvalStackArgumentType type);
Boolean PushOperator(EvalParameters *ep, EvalStackOperatorType type,
		     word data);
void PopOperator(EvalParameters *ep);
Boolean PopOperatorAndEval(EvalParameters *ep);
Boolean DereferenceCell(EvalParameters *ep);
Boolean CallDerefCell(EvalParameters *ep, word row, word column,
		      DerefFlags flags);
Boolean CallSpecialFunction(EvalParameters *ep, SpecialFunctions sf);
Boolean ReplaceArgumentWithError(EvalParameters *ep, byte error);
Boolean ParseFloatError(EvalParameters *ep);
void FunctionErrorFixupFPStack(word depth, word nNumeric);

/* parseStack.c */
void StacksRotateUp(EvalParameters *ep, word n);
void StacksRotateDown(EvalParameters *ep, word n);
void StacksDropArg(EvalParameters *ep);
void StacksDropNArgs(EvalParameters *ep, word n);

/* parseOperators.c */
typedef Boolean OperatorHandler(EvalParameters *ep);
extern OperatorHandler *const operatorHandlers[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1];
void Pop1Arg(EvalParameters *ep);
word GetNumberOfNumericArgs(EvalParameters *ep, word n);
Boolean PropogateErrorsCheckArgs(EvalParameters *ep, EvalStackArgumentType types,
				 word n);
Boolean PropogateError(EvalParameters *ep, byte error, word n);
Boolean FinishFloatOp(EvalParameters *ep, word n);
byte ParseCmpStringsNoCaseFlags(const char *s1, const char *s2, word n);
#define CF_SIGN		0x80	/* the flags of lahf */
#define CF_ZERO		0x40
Boolean OpRangeSeparator(EvalParameters *ep);
Boolean OpParserRangeIntersection(EvalParameters *ep);

/* parseDepend.c */
Boolean AddEntryToDependencyBlock(EvalParameters *ep,
				  EvalStackArgumentType type,
				  const byte *data);
Boolean FuncArgDependencies(EvalParameters *ep);
Boolean OpArgDependencies(EvalParameters *ep);

/* ------------------------------------------------------------------ */
/*
 * The environment of a function over a list of arguments and ranges
 * (parseConstants.def functionEnv): the asm's locals, which the
 * routines it called reached through bp.  FE_routine (the asm's near
 * routine) or FE_floatOp (a far Float routine) works on each number
 * once FE_argsReq numbers are there.
 */
typedef struct _FunctionEnv FunctionEnv;
typedef Boolean FunctionEnvRoutine(FunctionEnv *fe);
struct _FunctionEnv {
    EvalParameters	*FE_ep;
    word		FE_numArgs;
    FunctionEnvRoutine	*FE_routine;
    void		(*FE_floatOp)(void);
    word		FE_argsReq;
    Boolean		FE_returnSingleArg;
    Boolean		FE_ignoreEmpty;
    Boolean		FE_nonNumsOK;
    EvalStackArgumentType FE_curArgType;
    RangeEnumFlags	FE_cellRef;
    word		FE_cellCount;
    word		FE_numCount;
    byte		FE_errorCode;
    Boolean		FE_errorPropagated;
    FloatNum		FE_result1;	/* FE_threshold (IRR) */
    FloatNum		FE_result2;	/* FE_lowerBound */
    FloatNum		FE_result3;	/* FE_upperBound */
    byte		FE_miscFlag;
    word		FE_loopCount;
};

#define FUNCTION_IRR_THRESHOLD_EXP	5	/* done within 1/10^this */
#define FUNCTION_IRR_LOOP_COUNT	40
#define VF_FOR_ENTIRE_POPULATION	0x01

/* a range of the lookup functions (rangeInfoStruct) */
typedef struct {
    word	RIS_rowTop;
    word	RIS_columnLeft;
    word	RIS_rowBot;
    word	RIS_columnRight;
    word	RIS_rowOffset;
    word	RIS_colOffset;
    byte	RIS_searchFlag;
    word	RIS_curRow;
    word	RIS_curCol;
} RangeInfo;

#define LSF_VERTICAL	0x80

/* parseFunctionUtils.c */
void InitFunctionEnv(FunctionEnv *fe, EvalParameters *ep, word nArgs);
Boolean ProcessListOfArgs(FunctionEnv *fe);
Boolean CountNonEmptyInListOfArgs(FunctionEnv *fe);
Boolean DoRangeEnum(FunctionEnv *fe);
Boolean FunctionCheck0Args(EvalParameters *ep, word nArgs);
Boolean FunctionCheckNArgs(EvalParameters *ep, word nArgs, word n);
Boolean FunctionCheck1NumericArg(EvalParameters *ep, word nArgs);
Boolean FunctionCheckNNumericArgs(EvalParameters *ep, word nArgs, word n);
Boolean FunctionCheckNNonNegativeNumericArgs(EvalParameters *ep, word nArgs,
					     word n);
Boolean FunctionCheck1RangeArg(EvalParameters *ep, word nArgs);
Boolean FunctionCheck1StringArg(EvalParameters *ep, word nArgs);
Boolean FunctionCheckArgType(EvalParameters *ep, const byte *arg,
			     EvalStackArgumentType types);
Boolean FunctionCheckIntermediateResultCount(EvalParameters *ep, word n);
Boolean FunctionCleanUpNumOp(EvalParameters *ep, word nArgs, Boolean err);
Boolean FunctionCleanUpNumOpWithFunctionEnv(FunctionEnv *fe, Boolean err);
Boolean FunctionCleanUpBooleanOp(EvalParameters *ep, word nArgs, Boolean err);
Boolean FunctionCleanUpDateOp(EvalParameters *ep, word nArgs, Boolean err);
Boolean FunctionChangeArgToBoolean(EvalParameters *ep, Boolean err);
Boolean FunctionReturnFalse(EvalParameters *ep, word nArgs, Boolean err);
Boolean FunctionReturnTrue(EvalParameters *ep, word nArgs, Boolean err);
Boolean ArgStackPopAndLeaveArgType(EvalParameters *ep, word nArgs,
				   EvalStackArgumentType type);
Boolean StringOpGetIntArg(EvalParameters *ep, word *nArgs, word *value);
Boolean GetByteArg(EvalParameters *ep, word *nArgs, word *value);
Boolean GetWordArg(EvalParameters *ep, word *nArgs, word *value);
Boolean ReplaceWithString(EvalParameters *ep, const char *buf, word len);
void InitRangeInfo(RangeInfo *ri, const byte *arg);

/* the functions (parseFunct*.c): the argument count; TRUE for an error */
typedef Boolean FunctionHandler(EvalParameters *ep, word nArgs);
extern FunctionHandler *const functionHandlers[NUM_FUNCTIONS];

/* the function handlers, in the order of the FunctionIDs */
FunctionHandler FunctionAbs;
FunctionHandler FunctionACos;
FunctionHandler FunctionACosh;
FunctionHandler FunctionAnd;
FunctionHandler FunctionASin;
FunctionHandler FunctionASinh;
FunctionHandler FunctionATan;
FunctionHandler FunctionATan2;
FunctionHandler FunctionATanh;
FunctionHandler FunctionAvg;
FunctionHandler FunctionChar;
FunctionHandler FunctionChoose;
FunctionHandler FunctionClean;
FunctionHandler FunctionCode;
FunctionHandler FunctionCols;
FunctionHandler FunctionCos;
FunctionHandler FunctionCosh;
FunctionHandler FunctionCount;
FunctionHandler FunctionCTerm;
FunctionHandler FunctionDate;
FunctionHandler FunctionDateValue;
FunctionHandler FunctionDay;
FunctionHandler FunctionDDB;
FunctionHandler FunctionErr;
FunctionHandler FunctionExact;
FunctionHandler FunctionExp;
FunctionHandler FunctionFact;
FunctionHandler FunctionFalse;
FunctionHandler FunctionFind;
FunctionHandler FunctionFV;
FunctionHandler FunctionHLookup;
FunctionHandler FunctionHour;
FunctionHandler FunctionIf;
FunctionHandler FunctionIndex;
FunctionHandler FunctionInt;
FunctionHandler FunctionIRR;
FunctionHandler FunctionIsErr;
FunctionHandler FunctionIsNumber;
FunctionHandler FunctionIsString;
FunctionHandler FunctionLeft;
FunctionHandler FunctionLength;
FunctionHandler FunctionLn;
FunctionHandler FunctionLog;
FunctionHandler FunctionLower;
FunctionHandler FunctionMax;
FunctionHandler FunctionMid;
FunctionHandler FunctionMin;
FunctionHandler FunctionMinute;
FunctionHandler FunctionMod;
FunctionHandler FunctionMonth;
FunctionHandler FunctionN;
FunctionHandler FunctionNA;
FunctionHandler FunctionNow;
FunctionHandler FunctionNPV;
FunctionHandler FunctionOr;
FunctionHandler FunctionPi;
FunctionHandler FunctionPMT;
FunctionHandler FunctionProduct;
FunctionHandler FunctionProper;
FunctionHandler FunctionPV;
FunctionHandler FunctionRandomN;
FunctionHandler FunctionRandom;
FunctionHandler FunctionRate;
FunctionHandler FunctionRepeat;
FunctionHandler FunctionReplace;
FunctionHandler FunctionRight;
FunctionHandler FunctionRound;
FunctionHandler FunctionRows;
FunctionHandler FunctionSecond;
FunctionHandler FunctionSin;
FunctionHandler FunctionSinh;
FunctionHandler FunctionSLN;
FunctionHandler FunctionSqrt;
FunctionHandler FunctionStd;
FunctionHandler FunctionStdP;
FunctionHandler FunctionString;
FunctionHandler FunctionSum;
FunctionHandler FunctionSYD;
FunctionHandler FunctionTan;
FunctionHandler FunctionTanh;
FunctionHandler FunctionTerm;
FunctionHandler FunctionTime;
FunctionHandler FunctionTimeValue;
FunctionHandler FunctionToday;
FunctionHandler FunctionTrim;
FunctionHandler FunctionTrue;
FunctionHandler FunctionTrunc;
FunctionHandler FunctionUpper;
FunctionHandler FunctionValue;
FunctionHandler FunctionVar;
FunctionHandler FunctionVarP;
FunctionHandler FunctionVLookup;
FunctionHandler FunctionWeekday;
FunctionHandler FunctionYear;
FunctionHandler FunctionFilename;
FunctionHandler FunctionPage;
FunctionHandler FunctionPages;
FunctionHandler FunctionDegrees;
FunctionHandler FunctionRadians;


#endif
