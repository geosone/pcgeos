/*
 * parseVariables.c -- after parseVariables.asm: the tables of the
 * scanner (operators), the parser (the built-in functions by name), the
 * token sizes, the formatter (the operators as text, their precedence)
 * and the separators of the numbers (ParserLocalizeFormats, parseMain.c).
 * The SBCS tables without PIZZA's DB function.
 */
#include "parseInt.h"

/* two-character operators: <> >= <= */
const OperatorType operator2IDTable[NUM_OPERATOR2] = {
    OP_NOT_EQUAL,
    OP_GREATER_THAN_OR_EQUAL,
    OP_LESS_THAN_OR_EQUAL
};

const char operator2Table[NUM_OPERATOR2 * 2] = {
    '<', '>',
    '>', '=',
    '<', '='
};

const OperatorType operatorIDTable[NUM_OPERATORS] = {
    OP_PERCENT_MODULO,
    OP_EXPONENTIATION,
    OP_MULTIPLICATION,
    OP_DIVISION,
    OP_ADDITION,
    OP_SUBTRACTION_NEGATION,
    OP_LESS_THAN,
    OP_GREATER_THAN,
    OP_EQUAL,
    OP_STRING_CONCAT,
    OP_DIVISION_GRAPHIC,
    OP_NOT_EQUAL_GRAPHIC,
    OP_LESS_THAN_OR_EQUAL_GRAPHIC,
    OP_GREATER_THAN_OR_EQUAL_GRAPHIC
};

const char operatorTable[NUM_OPERATORS] = {
    '%', '^', '*', '/', '+', '-', '<', '>', '=', '&',
    (char) C_DIVISION, (char) C_NOTEQUAL, (char) C_LESSEQUAL,
    (char) C_GREATEREQUAL
};

const word funcIDTable[NUM_FUNCTIONS] = {
    FUNCTION_ID_ABS,
    FUNCTION_ID_ACOS,
    FUNCTION_ID_ACOSH,
    FUNCTION_ID_AND,
    FUNCTION_ID_ASIN,
    FUNCTION_ID_ASINH,
    FUNCTION_ID_ATAN,
    FUNCTION_ID_ATAN2,
    FUNCTION_ID_ATANH,
    FUNCTION_ID_AVG,
    FUNCTION_ID_CHAR,
    FUNCTION_ID_CHOOSE,
    FUNCTION_ID_CLEAN,
    FUNCTION_ID_CODE,
    FUNCTION_ID_COLS,
    FUNCTION_ID_COS,
    FUNCTION_ID_COSH,
    FUNCTION_ID_COUNT,
    FUNCTION_ID_CTERM,
    FUNCTION_ID_DATE,
    FUNCTION_ID_DATEVALUE,
    FUNCTION_ID_DAY,
    FUNCTION_ID_DDB,
    FUNCTION_ID_DEGREES,
    FUNCTION_ID_ERR,
    FUNCTION_ID_EXACT,
    FUNCTION_ID_EXP,
    FUNCTION_ID_FACT,
    FUNCTION_ID_FALSE,
    FUNCTION_ID_FILENAME,
    FUNCTION_ID_FIND,
    FUNCTION_ID_FV,
    FUNCTION_ID_HLOOKUP,
    FUNCTION_ID_HOUR,
    FUNCTION_ID_IF,
    FUNCTION_ID_INDEX,
    FUNCTION_ID_INT,
    FUNCTION_ID_IRR,
    FUNCTION_ID_ISERR,
    FUNCTION_ID_ISNUMBER,
    FUNCTION_ID_ISSTRING,
    FUNCTION_ID_LEFT,
    FUNCTION_ID_LENGTH,
    FUNCTION_ID_LN,
    FUNCTION_ID_LOG,
    FUNCTION_ID_LOWER,
    FUNCTION_ID_MAX,
    FUNCTION_ID_MID,
    FUNCTION_ID_MIN,
    FUNCTION_ID_MINUTE,
    FUNCTION_ID_MOD,
    FUNCTION_ID_MONTH,
    FUNCTION_ID_N,
    FUNCTION_ID_NA,
    FUNCTION_ID_NOW,
    FUNCTION_ID_NPV,
    FUNCTION_ID_OR,
    FUNCTION_ID_PAGE,
    FUNCTION_ID_PAGES,
    FUNCTION_ID_PI,
    FUNCTION_ID_PMT,
    FUNCTION_ID_PRODUCT,
    FUNCTION_ID_PROPER,
    FUNCTION_ID_PV,
    FUNCTION_ID_RADIANS,
    FUNCTION_ID_RANDOM_N,
    FUNCTION_ID_RANDOM,
    FUNCTION_ID_RATE,
    FUNCTION_ID_REPEAT,
    FUNCTION_ID_REPLACE,
    FUNCTION_ID_RIGHT,
    FUNCTION_ID_ROUND,
    FUNCTION_ID_ROWS,
    FUNCTION_ID_SECOND,
    FUNCTION_ID_SIN,
    FUNCTION_ID_SINH,
    FUNCTION_ID_SLN,
    FUNCTION_ID_SQRT,
    FUNCTION_ID_STD,
    FUNCTION_ID_STDP,
    FUNCTION_ID_STRING,
    FUNCTION_ID_SUM,
    FUNCTION_ID_SYD,
    FUNCTION_ID_TAN,
    FUNCTION_ID_TANH,
    FUNCTION_ID_TERM,
    FUNCTION_ID_TIME,
    FUNCTION_ID_TIMEVALUE,
    FUNCTION_ID_TODAY,
    FUNCTION_ID_TRIM,
    FUNCTION_ID_TRUE,
    FUNCTION_ID_TRUNC,
    FUNCTION_ID_UPPER,
    FUNCTION_ID_VALUE,
    FUNCTION_ID_VAR,
    FUNCTION_ID_VARP,
    FUNCTION_ID_VLOOKUP,
    FUNCTION_ID_WEEKDAY,
    FUNCTION_ID_YEAR,
};

/* (a count byte and the name, as the asm) */
const char *const funcTable[NUM_FUNCTIONS] = {
    "\003ABS",
    "\004ACOS",
    "\005ACOSH",
    "\003AND",
    "\004ASIN",
    "\005ASINH",
    "\004ATAN",
    "\005ATAN2",
    "\005ATANH",
    "\003AVG",
    "\004CHAR",
    "\006CHOOSE",
    "\005CLEAN",
    "\004CODE",
    "\004COLS",
    "\003COS",
    "\004COSH",
    "\005COUNT",
    "\005CTERM",
    "\004DATE",
    "\011DATEVALUE",
    "\003DAY",
    "\003DDB",
    "\007DEGREES",
    "\003ERR",
    "\005EXACT",
    "\003EXP",
    "\004FACT",
    "\005FALSE",
    "\010FILENAME",
    "\004FIND",
    "\002FV",
    "\007HLOOKUP",
    "\004HOUR",
    "\002IF",
    "\005INDEX",
    "\003INT",
    "\003IRR",
    "\005ISERR",
    "\010ISNUMBER",
    "\010ISSTRING",
    "\004LEFT",
    "\006LENGTH",
    "\002LN",
    "\003LOG",
    "\005LOWER",
    "\003MAX",
    "\003MID",
    "\003MIN",
    "\006MINUTE",
    "\003MOD",
    "\005MONTH",
    "\001N",
    "\002NA",
    "\003NOW",
    "\003NPV",
    "\002OR",
    "\004PAGE",
    "\005PAGES",
    "\002PI",
    "\003PMT",
    "\007PRODUCT",
    "\006PROPER",
    "\002PV",
    "\007RADIANS",
    "\007RANDOMN",
    "\006RANDOM",
    "\004RATE",
    "\006REPEAT",
    "\007REPLACE",
    "\005RIGHT",
    "\005ROUND",
    "\004ROWS",
    "\006SECOND",
    "\003SIN",
    "\004SINH",
    "\003SLN",
    "\004SQRT",
    "\003STD",
    "\004STDP",
    "\006STRING",
    "\003SUM",
    "\003SYD",
    "\003TAN",
    "\004TANH",
    "\004TERM",
    "\004TIME",
    "\011TIMEVALUE",
    "\005TODAY",
    "\004TRIM",
    "\004TRUE",
    "\005TRUNC",
    "\005UPPER",
    "\005VALUE",
    "\003VAR",
    "\004VARP",
    "\007VLOOKUP",
    "\007WEEKDAY",
    "\004YEAR",
};

/* the functions only for display (the expression is marked
 * PF_CONTAINS_DISPLAY_FUNC) */
const word displayOnlyTable[NUM_DISPLAY_ONLY] = {
    FUNCTION_ID_FILENAME,
    FUNCTION_ID_PAGE,
    FUNCTION_ID_PAGES
};

const byte parserTokenSizeTable[PARSER_TOKEN_OPERATOR + 1] = {
    PARSER_TOKEN_NUMBER_SIZE,
    PARSER_TOKEN_STRING_SIZE,
    PARSER_TOKEN_CELL_SIZE,
    0,				/* END_OF_EXPRESSION */
    0,				/* OPEN_PAREN */
    0,				/* CLOSE_PAREN */
    PARSER_TOKEN_NAME_SIZE,
    PARSER_TOKEN_FUNCTION_SIZE,
    0,				/* CLOSE_FUNCTION */
    0,				/* ARG_END */
    PARSER_TOKEN_OPERATOR_SIZE
};

/* the operators as text, a count byte first (by OperatorType) */
const char *const opFormatTable[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1] = {
    "\001:",			/* RANGE_SEPARATOR */
    "\001-",			/* NEGATION */
    "\001%",			/* PERCENT */
    "\001^",			/* EXPONENTIATION */
    "\001*",			/* MULTIPLICATION */
    "\001/",			/* DIVISION */
    "\003 % ",			/* MODULO */
    "\003 + ",			/* ADDITION */
    "\003 - ",			/* SUBTRACTION */
    "\003 = ",			/* EQUAL */
    "\004 <> ",			/* NOT_EQUAL */
    "\003 < ",			/* LESS_THAN */
    "\003 > ",			/* GREATER_THAN */
    "\004 <= ",			/* LESS_THAN_OR_EQUAL */
    "\004 >= ",			/* GREATER_THAN_OR_EQUAL */
    "\003 & ",			/* STRING_CONCAT */
    "\003 # ",			/* RANGE_INTERSECTION */
    "\003 \255 ",		/* NOT_EQUAL_GRAPHIC */
    "\003 \326 ",		/* DIVISION_GRAPHIC */
    "\003 \262 ",		/* LESS_THAN_OR_EQUAL_GRAPHIC */
    "\003 \263 "		/* GREATER_THAN_OR_EQUAL_GRAPHIC */
};

/* the precedence of the operators (by OperatorType) */
const byte opPrecedenceTable[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1] = {
    200,			/* RANGE_SEPARATOR */
    170,			/* NEGATION */
    170,			/* PERCENT */
    140,			/* EXPONENTIATION */
    110,			/* MULTIPLICATION */
    110,			/* DIVISION */
    80,				/* MODULO */
    50,				/* ADDITION */
    50,				/* SUBTRACTION */
    20,				/* EQUAL */
    20,				/* NOT_EQUAL */
    20,				/* LESS_THAN */
    20,				/* GREATER_THAN */
    20,				/* LESS_THAN_OR_EQUAL */
    20,				/* GREATER_THAN_OR_EQUAL */
    50,				/* STRING_CONCAT */
    190,			/* RANGE_INTERSECTION */
    20,				/* NOT_EQUAL_GRAPHIC */
    110,			/* DIVISION_GRAPHIC */
    20,				/* LESS_THAN_OR_EQUAL_GRAPHIC */
    20				/* GREATER_THAN_OR_EQUAL_GRAPHIC */
};

/* the separators of numbers and lists (localized at LCT_ATTACH) */
char decimalSep = '.';
char listSep = ',';
char argEndString[2] = { ',', ' ' };
