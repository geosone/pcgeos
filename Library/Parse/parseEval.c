/*
 * parseEval.c -- after parseEval.asm: evaluating parser tokens.  The
 * operators and functions wait on the operator stack (growing up from
 * the start of the scratch buffer) until their arguments are on the
 * argument stack (growing down from its end); numbers are on the float
 * stack too, unless only the dependencies are wanted
 * (EF_MAKE_DEPENDENCIES).  A name is evaluated in its definition, which
 * CT_LOCK_NAME gives, as if in parentheses.
 *
 * Port32: the stacks and the error are in the EvalParameters (see
 * CInclude/parse.h); the entries take them instead of es:di, es:bx and
 * al.  ParserEvalExpression has the interface of its C stub.
 */
#include "parseInt.h"

/* ------------------------------------------------------------------ */
/* the callback (CT_DEREF_CELL, CT_EVAL_FUNCTION...) and the stack */

/*
 * The callback got the argument stack and could push and pop: it hands
 * back the new top in *ret, or moves EP_argStack with the Push routines.
 */
static void TakeArgStack(EvalParameters *ep, byte *passed, byte *ret)
{
    if (ret != passed)
	ep->EP_argStack = ret;
}

/*
 * CT_DEREF_CELL: the cell's value pushed, the reference on top popped
 * first unless DF_DONT_POP_ARGUMENT.
 */
Boolean CallDerefCell(EvalParameters *ep, word row, word column,
		      DerefFlags flags)
{
    byte *arg = ep->EP_argStack;
    C_CallbackStruct *cs;

    cs = ParseCallbackBegin(&ep->EP_common, CT_DEREF_CELL);
    cs->C_u.CT_dc.argStack = arg;
    cs->C_u.CT_dc.opFnStack = ep->EP_opStack;
    cs->C_u.CT_dc.row = row;
    cs->C_u.CT_dc.column = (byte) column;
    cs->C_u.CT_dc.derefFlags = flags;
    cs->C_u.CT_dc.newArgStack = arg;
    cs->C_u.CT_dc.errorOccurred = 0;
    ParseCallbackCall(&ep->EP_common);
    TakeArgStack(ep, arg, cs->C_u.CT_dc.newArgStack);
    if (CB_FLAG(cs->C_u.CT_dc.errorOccurred))
	return EvalError(ep, cs->C_u.CT_dc.error);
    return FALSE;
}

/*
 * CT_SPECIAL_FUNCTION: the value of FILENAME, PAGE or PAGES pushed.
 */
Boolean CallSpecialFunction(EvalParameters *ep, SpecialFunctions sf)
{
    byte *arg = ep->EP_argStack;
    C_CallbackStruct *cs;

    cs = ParseCallbackBegin(&ep->EP_common, CT_SPECIAL_FUNCTION);
    cs->C_u.CT_sf.argStack = arg;
    cs->C_u.CT_sf.opFnStack = ep->EP_opStack;
    cs->C_u.CT_sf.specialFunction = sf;
    cs->C_u.CT_sf.newArgStack = arg;
    cs->C_u.CT_sf.errorOccurred = 0;
    ParseCallbackCall(&ep->EP_common);
    TakeArgStack(ep, arg, cs->C_u.CT_sf.newArgStack);
    if (CB_FLAG(cs->C_u.CT_sf.errorOccurred))
	return EvalError(ep, cs->C_u.CT_sf.error);
    return FALSE;
}

/* the size of the data of an argument type */
word GetArgumentSize(EvalStackArgumentType type)
{
    if (type & ESAT_ERROR)
	return EVAL_ERROR_DATA_SIZE;
    if (type & ESAT_RANGE)
	return EVAL_RANGE_DATA_SIZE;
    if (type & ESAT_STRING)
	return EVAL_STRING_DATA_SIZE;
    EC_ERROR_IF(!(type & ESAT_NUMBER), ILLEGAL_ARGUMENT_TO_GET_ARG_SIZE);
    return 0;
}

/* TRUE (out of stack space) if the stacks have met */
static Boolean CheckStackPointers(EvalParameters *ep)
{
    if (ep->EP_argStack < ep->EP_opStack ||
	ep->EP_argStack - ep->EP_opStack <= OSE_SIZE)
	return EvalError(ep, PSEE_OUT_OF_STACK_SPACE);
    return FALSE;
}

/*
 * Push an argument of the type with size bytes past its data (a
 * string's characters); its data is ASE_DATA(EP_argStack).  The cell
 * on top is dereferenced first.
 */
Boolean _pascal ParserEvalPushArgument(EvalParameters *ep,
				       EvalStackArgumentType type, word size)
{
    word n;

    EC_ERROR_IF(type > (ESAT_EMPTY | ESAT_ERROR | ESAT_RANGE | ESAT_STRING |
			ESAT_NUMBER | ESAT_NUM_TYPE), EVAL_BAD_ARGUMENT_TYPE);
    if (type == ESAT_ERROR)
	ep->EP_flags |= EF_ERROR_PUSHED;
    if (DereferenceCell(ep))
	return TRUE;
    n = (word) (GetArgumentSize(type) + size + 1);
    ep->EP_argStack -= n;
    if (CheckStackPointers(ep)) {
	ep->EP_argStack += n;
	return TRUE;
    }
    ASE_TYPE(ep->EP_argStack) = type;
    return FALSE;
}

void _pascal ParserEvalPopNArgs(EvalParameters *ep, word n)
{
    byte *p = ep->EP_argStack;
    word size;

    while (n--) {
	EC_ERROR_IF(ASE_TYPE(p) == ESAT_TOP_OF_STACK,
		    EVAL_CANT_POP_ARGUMENT_TOP_OF_STACK);
	size = (word) (GetArgumentSize(ASE_TYPE(p)) + 1);
	if (ASE_TYPE(p) & ESAT_STRING)
	    size = (word) (size + ASE_STRING_LENGTH(p) + 1);
	p += size;
    }
    ep->EP_argStack = p;
}

/*
 * Call back for the top nArgs arguments, the top one first (number 0),
 * each in turn on top of the stack; TRUE (the callback's) stops.  The
 * stack is as before afterwards.
 */
Boolean _pascal ParserEvalForeachArg(EvalParameters *ep, word nArgs,
	PCB(Boolean, callback, (EvalParameters *, word, void *)), void *data)
{
    byte *save = ep->EP_argStack;
    Boolean err = FALSE;
    word i = 0;

    while (nArgs) {
	err = callback(ep, i, data);
	if (err || !--nArgs)
	    break;
	ParserEvalPopNArgs(ep, 1);
	i++;
    }
    ep->EP_argStack = save;
    return err;
}

/* the operators */

Boolean PushOperator(EvalParameters *ep, EvalStackOperatorType type,
		     word data)
{
    byte *p;

    EC_ERROR_IF(type > ESOT_TOP_OF_STACK, EVAL_BAD_OPERATOR_TYPE);
    ep->EP_opStack += OSE_SIZE;
    if (CheckStackPointers(ep)) {
	ep->EP_opStack -= OSE_SIZE;
	return TRUE;
    }
    p = ep->EP_opStack;
    OSE_TYPE(p) = type;
    if (type == ESOT_OPERATOR) {
	OSE_OP(p) = (byte) data;
    } else if (type == ESOT_FUNCTION) {
	ParseSetWord(p + 1, data);
	ParseSetWord(p + 3, 0);
    }
    return FALSE;
}

void PopOperator(EvalParameters *ep)
{
    EC_ERROR_IF(OSE_TYPE(ep->EP_opStack) == ESOT_TOP_OF_STACK,
		EVAL_CANT_POP_OPERATOR_TOP_OF_STACK);
    ep->EP_opStack -= OSE_SIZE;
}

/* ------------------------------------------------------------------ */
/* pushing constants and references */

Boolean _pascal ParserEvalPushNumericConstant(EvalParameters *ep,
					      FloatNum *number)
{
    if (ParserEvalPushArgument(ep, ESAT_NUMBER, 0))
	return TRUE;
    if (!(ep->EP_flags & EF_MAKE_DEPENDENCIES))
	FloatPushNumber(number);
    return FALSE;
}

Boolean _pascal ParserEvalPushNumericConstantWord(EvalParameters *ep,
						  word value)
{
    if (ParserEvalPushArgument(ep, ESAT_NUMBER, 0))
	return TRUE;
    if (!(ep->EP_flags & EF_MAKE_DEPENDENCIES))
	FloatWordToFloat(value);
    return FALSE;
}

/* a string of length characters (and the null after them) */
Boolean _pascal ParserEvalPushStringConstant(EvalParameters *ep,
					     const char *str, word length)
{
    byte *p;

    EC_ERROR_IF(length > MAX_STRING_LENGTH, PARSE_STRING_TOO_LONG);
    if (ParserEvalPushArgument(ep, ESAT_STRING, (word) (length + 1)))
	return TRUE;
    p = ep->EP_argStack;
    ParseSetWord(ASE_DATA(p), length);
    memcpy(ASE_STRING(p), str, length);
    ASE_STRING(p)[length] = 0;
    return FALSE;
}

/* a reference relative to CP_row/CP_column made absolute; TRUE if out
 * of the sheet */
static Boolean AdjustForRelativeReference(EvalParameters *ep, byte *ref)
{
    CommonParameters *cp = &ep->EP_common;
    word v, rc;

    rc = ParseGetWord(ref);
    v = (word) ((sword) (word) ((rc & CRC_VALUE) << 1) >> 1);
    if (!(rc & CRC_ABSOLUTE))
	v = (word) (v + cp->CP_row);
    if (v > cp->CP_maxRow)
	return EvalError(ep, PSEE_ROW_OUT_OF_RANGE);
    ParseSetWord(ref, (word) (v | CRC_ABSOLUTE));
    rc = ParseGetWord(ref + 2);
    v = (word) ((sword) (word) ((rc & CRC_VALUE) << 1) >> 1);
    if (!(rc & CRC_ABSOLUTE))
	v = (word) (v + cp->CP_column);
    if (v > cp->CP_maxColumn)
	return EvalError(ep, PSEE_COLUMN_OUT_OF_RANGE);
    ParseSetWord(ref + 2, (word) (v | CRC_ABSOLUTE));
    return FALSE;
}

/* a range, its cells made absolute (an error in its place if outside) */
Boolean _pascal ParserEvalPushRange(EvalParameters *ep,
				    const EvalRangeData *range)
{
    byte *data;

    if (ParserEvalPushArgument(ep, ESAT_RANGE, 0))
	return TRUE;
    data = ASE_DATA(ep->EP_argStack);
    ParseSetRange(data, range);
    if (AdjustForRelativeReference(ep, data) ||
	AdjustForRelativeReference(ep, data + 4))
	return ReplaceArgumentWithError(ep, ep->EP_error);
    return FALSE;
}

/* a cell: a range of one cell */
Boolean _pascal ParserEvalPushCellReference(EvalParameters *ep, word row,
					    word column)
{
    EvalRangeData r;

    r.ERD_firstCell.CR_row = r.ERD_lastCell.CR_row = row;
    r.ERD_firstCell.CR_column = r.ERD_lastCell.CR_column = column;
    return ParserEvalPushRange(ep, &r);
}

Boolean _pascal ParserEvalPropagateEvalError(EvalParameters *ep, word nArgs,
					     byte error)
{
    return PropogateError(ep, error, nArgs);
}

Boolean ReplaceArgumentWithError(EvalParameters *ep, byte error)
{
    return PropogateError(ep, error, 1);
}

/* ------------------------------------------------------------------ */
/* dereferencing cells */

/*
 * A reference to a single cell on top becomes the cell's value
 * (CT_DEREF_CELL), unless it is the argument of a range operator.
 */
Boolean DereferenceCell(EvalParameters *ep)
{
    byte *op = ep->EP_opStack, *arg = ep->EP_argStack;
    word row, column;

    if (ep->EP_flags & EF_MAKE_DEPENDENCIES)
	return FALSE;
    if (OSE_TYPE(op) == ESOT_OPERATOR &&
	(OSE_OP(op) == OP_RANGE_SEPARATOR ||
	 OSE_OP(op) == OP_RANGE_INTERSECTION))
	return FALSE;
    if (!(ASE_TYPE(arg) & ESAT_RANGE))
	return FALSE;
    row = ParseGetWord(arg + 1);
    if (row != ParseGetWord(arg + 5))
	return FALSE;
    column = ParseGetWord(arg + 3);
    if (column != ParseGetWord(arg + 7))
	return FALSE;
    return CallDerefCell(ep, (word) (row & CRC_VALUE),
			 (word) (column & CRC_VALUE), 0);
}

/* ------------------------------------------------------------------ */
/* the float stack */

/*
 * TRUE if the number on top of the float stack is an error (an infinity
 * or the general error): what the carry of the Float routines said.
 */
Boolean ParseFloatError(EvalParameters *ep)
{
    FloatNum f;

    FloatDup();
    FloatPopNumber(&f);
    if ((f.F_exponent & 0x7fff) != 0x7fff)
	return FALSE;
    if (f.F_mantissa_wd3 == 0x8000 && !f.F_mantissa_wd2 &&
	!f.F_mantissa_wd1 && !f.F_mantissa_wd0)
	return EvalError(ep, (byte) ((f.F_exponent & 0x8000) ?
				     PSEE_FLOAT_NEG_INFINITY :
				     PSEE_FLOAT_POS_INFINITY));
    return EvalError(ep, PSEE_FLOAT_GEN_ERR);
}

/*
 * A function or operator that left an error: drop what it left on the
 * float stack above the numbers below its arguments.
 */
void FunctionErrorFixupFPStack(word depth, word nNumeric)
{
    sword n = (sword) (FloatDepth() - (depth - nNumeric));

    EC_ERROR_IF(n < 0, FUNCTION_BAD_FP_STACK_DEPTH);
    while (n-- > 0)
	FloatDrop();
}

/* the float stack as it was, the result kept if it is a number */
static void FixupFPStack(EvalParameters *ep, Boolean err)
{
    FloatNum f;

    if (err || (ep->EP_flags & EF_MAKE_DEPENDENCIES) ||
	!(ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)) {
	FloatSetStackPointer(ep->EP_fpStack);
	return;
    }
    if (ep->EP_flags & EF_ERROR_PUSHED) {
	FloatPopNumber(&f);
	FloatSetStackPointer(ep->EP_fpStack);
	FloatPushNumber(&f);
    }
}

/* ------------------------------------------------------------------ */
/* evaluating operators and functions */

Boolean PopOperatorAndEval(EvalParameters *ep)
{
    byte *op = ep->EP_opStack;
    C_CallbackStruct *cs;
    word depth, nArgs, nNumeric, id;
    byte *arg;
    Boolean err;

    EC_ERROR_IF(OSE_TYPE(op) == ESOT_TOP_OF_STACK,
		EVAL_CANT_POP_AND_EVAL_TOP_OF_STACK);
    EC_ERROR_IF(OSE_TYPE(op) == ESOT_OPEN_PAREN,
		EVAL_OPEN_PAREN_SHOULD_NOT_BE_ON_OPERATOR_STACK);
    if (DereferenceCell(ep))
	return TRUE;
    if (ep->EP_flags & EF_MAKE_DEPENDENCIES) {
	if (OSE_TYPE(op) == ESOT_FUNCTION)
	    err = FuncArgDependencies(ep);
	else
	    err = OpArgDependencies(ep);
	if (err)
	    return TRUE;
	PopOperator(ep);
	return FALSE;
    }
    depth = FloatDepth();
    if (OSE_TYPE(op) == ESOT_FUNCTION) {
	nArgs = OSE_NARGS(op);
	nNumeric = GetNumberOfNumericArgs(ep, nArgs);
	id = OSE_FUNCTION_ID(op);
	if (id >= FUNCTION_ID_FIRST_EXTERNAL_FUNCTION_BASE) {
	    arg = ep->EP_argStack;
	    cs = ParseCallbackBegin(&ep->EP_common, CT_EVAL_FUNCTION);
	    cs->C_u.CT_ef.numArgs = nArgs;
	    cs->C_u.CT_ef.funcID = id;
	    cs->C_u.CT_ef.opStack = op;
	    cs->C_u.CT_ef.argStack = arg;
	    cs->C_u.CT_ef.errorOccurred = 0;
	    ParseCallbackCall(&ep->EP_common);
	    TakeArgStack(ep, arg, cs->C_u.CT_ef.argStack);
	    err = CB_FLAG(cs->C_u.CT_ef.errorOccurred);
	    if (err)
		ep->EP_error = cs->C_u.CT_ef.error;
	} else {
	    EC_ERROR_IF((id >> 1) >= NUM_FUNCTIONS, ILLEGAL_FUNCTION_INDEX);
	    err = functionHandlers[id >> 1](ep, nArgs);
	}
    } else {
	EC_ERROR_IF(OSE_TYPE(op) != ESOT_OPERATOR,
		    EVAL_TOP_OF_OPSTACK_NOT_OPERATOR_OR_FUNCTION);
	/* (the operator counted its numbers in PropogateErrorsCheckArgs) */
	nNumeric = GetNumberOfNumericArgs(ep,
		(word) ((OSE_OP(op) == OP_NEGATION ||
			 OSE_OP(op) == OP_PERCENT) ? 1 : 2));
	err = operatorHandlers[OSE_OP(op)](ep);
    }
    if (err)
	return TRUE;
    if (ASE_TYPE(ep->EP_argStack) & ESAT_ERROR)
	FunctionErrorFixupFPStack(depth, nNumeric);
    PopOperator(ep);
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* the tokens */

static Boolean EvalOpenParen(EvalParameters *ep)
{
    return PushOperator(ep, ESOT_OPEN_PAREN, 0);
}

static Boolean EvalCloseParen(EvalParameters *ep)
{
    while (OSE_TYPE(ep->EP_opStack) != ESOT_OPEN_PAREN)
	if (PopOperatorAndEval(ep))
	    return TRUE;
    PopOperator(ep);
    return FALSE;
}

static Boolean EvalCloseFunction(EvalParameters *ep)
{
    return PopOperatorAndEval(ep);
}

/* the end of an argument: evaluate it, count it for its function */
static Boolean EvalArgEnd(EvalParameters *ep)
{
    byte *op;

    if (DereferenceCell(ep))
	return TRUE;
    while (OSE_TYPE(ep->EP_opStack) != ESOT_FUNCTION)
	if (PopOperatorAndEval(ep))
	    return TRUE;
    op = ep->EP_opStack;
    ParseSetWord(op + 3, (word) (OSE_NARGS(op) + 1));
    return FALSE;
}

/* evaluate what binds tighter than the operator, then push it */
static Boolean EvalOperator(EvalParameters *ep, byte opID)
{
    byte *op;

    for (;;) {
	op = ep->EP_opStack;
	if (OSE_TYPE(op) != ESOT_OPERATOR)
	    break;
	if (OSE_OP(op) == OP_NEGATION && opID == OP_NEGATION)
	    break;
	if (opPrecedenceTable[opID] > opPrecedenceTable[OSE_OP(op)])
	    break;
	if (PopOperatorAndEval(ep))
	    return TRUE;
    }
    return PushOperator(ep, ESOT_OPERATOR, opID);
}

/* the end of a name's definition: back to where the name was */
static void UnwindOneNesting(EvalParameters *ep, byte **tok)
{
    C_CallbackStruct *cs;

    ep->EP_nestedLevel--;
    cs = ParseCallbackBegin(&ep->EP_common, CT_UNLOCK);
    cs->C_u.CT_ul.dataPtr = ep->EP_nestedDefs[ep->EP_nestedLevel];
    ParseCallbackCall(&ep->EP_common);
    if (tok)
	*tok = ep->EP_nestedAddresses[ep->EP_nestedLevel];
}

/* TRUE if the name was met on the way here: it refers to itself */
static Boolean CheckCircularNameRef(EvalParameters *ep, const byte *next)
{
    word i = ep->EP_nestedLevel;

    while (i)
	if (ep->EP_nestedAddresses[--i] == next)
	    return TRUE;
    return FALSE;
}

/* a name: on in its definition, as in parentheses */
static Boolean EvalName(EvalParameters *ep, byte **tok)
{
    C_CallbackStruct *cs;
    word level = ep->EP_nestedLevel, name;
    byte *data = *tok;

    if (level == EVAL_MAX_NESTED_LEVELS)
	return EvalError(ep, PSEE_NESTING_TOO_DEEP);
    *tok += PARSER_TOKEN_NAME_SIZE;
    if ((ep->EP_flags & EF_MAKE_DEPENDENCIES) && !level) {
	if (AddEntryToDependencyBlock(ep, ESAT_NAME, data))
	    return TRUE;
	if (ep->EP_flags & EF_ONLY_NAMES)
	    return PropogateError(ep, PSEE_CIRC_NAME_REF, 0);
    }
    name = ParseGetWord(data);
    ep->EP_nestedAddresses[level] = *tok;
    if (CheckCircularNameRef(ep, *tok))
	return PropogateError(ep, PSEE_CIRC_NAME_REF, 0);
    cs = ParseCallbackBegin(&ep->EP_common, CT_LOCK_NAME);
    cs->C_u.CT_ln.nameToken = name;
    cs->C_u.CT_ln.errorOccurred = 0;
    ParseCallbackCall(&ep->EP_common);
    if (CB_FLAG(cs->C_u.CT_ln.errorOccurred)) {
	if (cs->C_u.CT_ln.error == PSEE_UNDEFINED_NAME)
	    return PropogateError(ep, PSEE_UNDEFINED_NAME, 0);
	return EvalError(ep, cs->C_u.CT_ln.error);
    }
    ep->EP_nestedDefs[level] = cs->C_u.CT_ln.defPtr;
    *tok = cs->C_u.CT_ln.defPtr;
    ep->EP_nestedLevel++;
    return EvalOpenParen(ep);
}

/*
 * The end of the expression, or of a name's definition (then *type
 * becomes PARSER_TOKEN_CLOSE_PAREN to go on).
 */
static Boolean EvalEndOfExpression(EvalParameters *ep, byte **tok,
				   byte *type)
{
    byte *arg;

    if (ep->EP_nestedLevel) {
	UnwindOneNesting(ep, tok);
	*type = PARSER_TOKEN_CLOSE_PAREN;
	return EvalCloseParen(ep);
    }
    while (OSE_TYPE(ep->EP_opStack) != ESOT_TOP_OF_STACK)
	if (PopOperatorAndEval(ep))
	    return TRUE;
    if (ep->EP_flags & EF_KEEP_LAST_CELL)
	return FALSE;
    if (ep->EP_flags & EF_MAKE_DEPENDENCIES) {
	arg = ep->EP_argStack;
	return AddEntryToDependencyBlock(ep, ASE_TYPE(arg), ASE_DATA(arg));
    }
    return DereferenceCell(ep);
}

/* the dependency list and the names of a failed evaluation */
static void RecoverFromError(EvalParameters *ep)
{
    MemHandle h = ep->EP_depHandle;

    ep->EP_depHandle = 0;
    if (h) {
	MemUnlock(h);
	MemFree(h);
    }
    while (ep->EP_nestedLevel)
	UnwindOneNesting(ep, NULL);
}

/*
 * Evaluate the tokens with the stacks in the scratch buffer of size
 * bytes; the result is the top argument (EP_argStack).
 */
static Boolean EvalExpression(EvalParameters *ep, byte *tokens,
			      byte *scratch, word size)
{
    byte *tok = tokens, type, *data;
    FloatNum f;
    Boolean err;

    ep->EP_fpStack = (word) FloatGetStackPointer();
    ep->EP_depHandle = 0;
    ep->EP_flags &= ~EF_ERROR_PUSHED;
    ep->EP_opStack = scratch;
    OSE_TYPE(scratch) = ESOT_TOP_OF_STACK;
    ep->EP_argStack = scratch + size - 1;
    ASE_TYPE(ep->EP_argStack) = ESAT_TOP_OF_STACK;
    ep->EP_nestedLevel = 0;
    do {
	type = *tok++;
	data = tok;
	switch (type) {
	case PARSER_TOKEN_NUMBER:
	    ParseGetFloat(data, &f);
	    tok += PARSER_TOKEN_NUMBER_SIZE;
	    err = ParserEvalPushNumericConstant(ep, &f);
	    break;
	case PARSER_TOKEN_STRING:
	    err = ParserEvalPushStringConstant(ep,
			(const char *) data + PARSER_TOKEN_STRING_SIZE,
			ParseGetWord(data));
	    if (!err)
		tok += PARSER_TOKEN_STRING_SIZE + ParseGetWord(data);
	    break;
	case PARSER_TOKEN_CELL:
	    tok += PARSER_TOKEN_CELL_SIZE;
	    err = ParserEvalPushCellReference(ep, ParseGetWord(data),
					      ParseGetWord(data + 2));
	    break;
	case PARSER_TOKEN_END_OF_EXPRESSION:
	    err = EvalEndOfExpression(ep, &tok, &type);
	    break;
	case PARSER_TOKEN_OPEN_PAREN:
	    err = EvalOpenParen(ep);
	    break;
	case PARSER_TOKEN_CLOSE_PAREN:
	    err = EvalCloseParen(ep);
	    break;
	case PARSER_TOKEN_NAME:
	    err = EvalName(ep, &tok);
	    break;
	case PARSER_TOKEN_FUNCTION:
	    tok += PARSER_TOKEN_FUNCTION_SIZE;
	    err = PushOperator(ep, ESOT_FUNCTION, ParseGetWord(data));
	    break;
	case PARSER_TOKEN_CLOSE_FUNCTION:
	    err = EvalCloseFunction(ep);
	    break;
	case PARSER_TOKEN_ARG_END:
	    err = EvalArgEnd(ep);
	    break;
	case PARSER_TOKEN_OPERATOR:
	    tok += PARSER_TOKEN_OPERATOR_SIZE;
	    err = EvalOperator(ep, *data);
	    break;
	default:
	    EC_ERROR(EVAL_ILLEGAL_PARSER_TOKEN);
	    err = EvalError(ep, PSEE_GENERAL);
	    break;
	}
    } while (!err && type != PARSER_TOKEN_END_OF_EXPRESSION);
    if (err)
	RecoverFromError(ep);
    FixupFPStack(ep, err);
    return err;
}

/*
 * Evaluate the tokens, with bufSize bytes of scratchBuffer for the
 * stacks; the result (an ArgumentStackElement) goes to resultsBuffer.
 * Returns 0, or the ParserScannerEvaluatorError.
 *
 * (The asm stub copied bufSize bytes from the result on, past the end
 * of the scratch buffer; here only to its end.)
 */
int _pascal ParserEvalExpression(byte *tokenBuffer, byte *scratchBuffer,
				 byte *resultsBuffer, word bufSize,
				 CEvalStruct *evalParams)
{
    EvalParameters *ep = &evalParams->CE_parameters;
    ParseCallbackContext ctx;
    Boolean err;

    PARSE_EC(ParseECCheckEvalParameters(evalParams));
    ParseCallbackSetup(&ep->EP_common, &ctx, evalParams->CE_callbackPtr,
		       &evalParams->CE_callbackStruct, ep);
    err = EvalExpression(ep, tokenBuffer, scratchBuffer, bufSize);
    ep->EP_common.CP_callback = NULL;
    if (err)
	return ep->EP_error;
    memcpy(resultsBuffer, ep->EP_argStack,
	   (size_t) (scratchBuffer + bufSize - ep->EP_argStack));
    return 0;
}

/* the function handlers, in the order of the FunctionIDs (id / 2) */
FunctionHandler *const functionHandlers[NUM_FUNCTIONS] = {
    FunctionAbs,
    FunctionACos,
    FunctionACosh,
    FunctionAnd,
    FunctionASin,
    FunctionASinh,
    FunctionATan,
    FunctionATan2,
    FunctionATanh,
    FunctionAvg,
    FunctionChar,
    FunctionChoose,
    FunctionClean,
    FunctionCode,
    FunctionCols,
    FunctionCos,
    FunctionCosh,
    FunctionCount,
    FunctionCTerm,
    FunctionDate,
    FunctionDateValue,
    FunctionDay,
    FunctionDDB,
    FunctionErr,
    FunctionExact,
    FunctionExp,
    FunctionFact,
    FunctionFalse,
    FunctionFind,
    FunctionFV,
    FunctionHLookup,
    FunctionHour,
    FunctionIf,
    FunctionIndex,
    FunctionInt,
    FunctionIRR,
    FunctionIsErr,
    FunctionIsNumber,
    FunctionIsString,
    FunctionLeft,
    FunctionLength,
    FunctionLn,
    FunctionLog,
    FunctionLower,
    FunctionMax,
    FunctionMid,
    FunctionMin,
    FunctionMinute,
    FunctionMod,
    FunctionMonth,
    FunctionN,
    FunctionNA,
    FunctionNow,
    FunctionNPV,
    FunctionOr,
    FunctionPi,
    FunctionPMT,
    FunctionProduct,
    FunctionProper,
    FunctionPV,
    FunctionRandomN,
    FunctionRandom,
    FunctionRate,
    FunctionRepeat,
    FunctionReplace,
    FunctionRight,
    FunctionRound,
    FunctionRows,
    FunctionSecond,
    FunctionSin,
    FunctionSinh,
    FunctionSLN,
    FunctionSqrt,
    FunctionStd,
    FunctionStdP,
    FunctionString,
    FunctionSum,
    FunctionSYD,
    FunctionTan,
    FunctionTanh,
    FunctionTerm,
    FunctionTime,
    FunctionTimeValue,
    FunctionToday,
    FunctionTrim,
    FunctionTrue,
    FunctionTrunc,
    FunctionUpper,
    FunctionValue,
    FunctionVar,
    FunctionVarP,
    FunctionVLookup,
    FunctionWeekday,
    FunctionYear,
    FunctionFilename,
    FunctionPage,
    FunctionPages,
    FunctionDegrees,
    FunctionRadians,
};
