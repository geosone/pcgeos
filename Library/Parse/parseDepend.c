/*
 * parseDepend.c -- after parseDepend.asm: the dependencies.
 *
 * Evaluating with EF_MAKE_DEPENDENCIES gathers the ranges, names and
 * external functions an expression refers to in a dependency block
 * (EP_depHandle: a DependencyBlock header, then type bytes, each with
 * the data of its argument type).  ParserAddDependencies and
 * ParserRemoveDependencies then put the cell (CP_row, CP_column) into,
 * or take it out of, the dependency list of every cell the block names.
 *
 * A cell's dependency list is a chain of DB items in the spreadsheet's
 * file: the cell's data starts with the DB item of the first (item, then
 * group: an fptr's offset and segment), each starts with the DB item of
 * the next (DependencyListHeader), then the entries (Dependency: a row
 * word, a column byte), sorted.  The layout is that of the DOS16 files;
 * it is read and written byte by byte.
 *
 * Port32: the entries take the C structures (CDependencyStruct) and
 * return 0 or the error, as the C stubs of the other entries; the
 * callbacks of ParserForeachPrecedent/Reference/Token are C routines.
 */
#include "parseInt.h"

/* ------------------------------------------------------------------ */
/* gathering the dependencies of an expression */

/* does the argument need a dependency (a range in the spreadsheet)? */
static Boolean NeedDependency(EvalParameters *ep, EvalStackArgumentType type,
			      const byte *data)
{
    CommonParameters *cp = &ep->EP_common;

    if (type == ESAT_NAME || type == ESAT_FUNCTION)
	return TRUE;
    if (!(type & ESAT_RANGE))
	return FALSE;
    return (ParseGetWord(data) & CRC_VALUE) <= cp->CP_maxRow &&
	(ParseGetWord(data + 4) & CRC_VALUE) <= cp->CP_maxRow &&
	(ParseGetWord(data + 2) & CRC_VALUE) <= cp->CP_maxColumn &&
	(ParseGetWord(data + 6) & CRC_VALUE) <= cp->CP_maxColumn;
}

/*
 * The argument into the dependency block (made if there is none).  (A
 * name's data are its token, 2 bytes; the asm copied the 8 of a range
 * from the token stream, here the rest is 0.)
 */
Boolean AddEntryToDependencyBlock(EvalParameters *ep,
				  EvalStackArgumentType type,
				  const byte *data)
{
    MemHandle mh = ep->EP_depHandle;
    word size, old;
    byte *p;

    if ((ep->EP_flags & EF_NO_NAMES) && type == ESAT_NAME)
	return FALSE;
    if ((ep->EP_flags & EF_ONLY_NAMES) && type != ESAT_NAME)
	return FALSE;
    if (type == ESAT_FUNCTION &&
	ParseGetWord(data) < FUNCTION_ID_FIRST_EXTERNAL_FUNCTION)
	return FALSE;
    if (!NeedDependency(ep, type, data))
	return FALSE;
    size = GetArgumentSize(type);
    if (!mh) {
	mh = MemAlloc(sizeof(DependencyBlock), HF_SWAPABLE, HAF_LOCK);
	if (!mh)
	    return EvalError(ep, PSEE_TOO_MANY_DEPENDENCIES);
	ep->EP_depHandle = mh;
	p = MemDeref(mh);
	ParseSetWord(p, sizeof(DependencyBlock));
	MemUnlock(mh);
    }
    p = MemLock(mh);
    old = ParseGetWord(p);
    MemUnlock(mh);
    if (!MemReAlloc(mh, (word) (old + size + 1), 0))
	return EvalError(ep, PSEE_TOO_MANY_DEPENDENCIES);
    p = MemLock(mh);
    p[old] = type;
    if (type == ESAT_NAME) {
	memset(p + old + 1, 0, size);
	memcpy(p + old + 1, data, PARSER_TOKEN_NAME_SIZE);
    } else {
	memcpy(p + old + 1, data, size);
    }
    ParseSetWord(p, (word) (old + size + 1));
    MemUnlock(mh);
    return FALSE;
}

/* the top count arguments into the block, popped */
static Boolean ArgDependencies(EvalParameters *ep, word count)
{
    byte *arg;

    EC_ERROR_IF((byte) count == 0xff, ARG_COUNT_IS_VERY_UNREASONABLE);
    for (; count; count--) {
	arg = ep->EP_argStack;
	if (AddEntryToDependencyBlock(ep, ASE_TYPE(arg), ASE_DATA(arg)))
	    return TRUE;
	ParserEvalPopNArgs(ep, 1);
    }
    return FALSE;
}

/* a function's arguments, and itself; a number in their place */
Boolean FuncArgDependencies(EvalParameters *ep)
{
    byte *op = ep->EP_opStack;

    if (ArgDependencies(ep, OSE_NARGS(op)) ||
	AddEntryToDependencyBlock(ep, ESAT_FUNCTION, op + 1))
	return TRUE;
    return ParserEvalPushArgument(ep, ESAT_NUMBER, 0);
}

/* the arguments of the operators; -1: the range operators do theirs */
static const sbyte opArgCountTable[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1] = {
    -1,		/* RANGE_SEPARATOR */
    1,		/* NEGATION */
    1,		/* PERCENT */
    2, 2, 2, 2, 2, 2,	/* EXPONENTIATION ... SUBTRACTION */
    2, 2, 2, 2, 2, 2,	/* EQUAL ... GREATER_THAN_OR_EQUAL */
    2,		/* STRING_CONCAT */
    -1,		/* RANGE_INTERSECTION */
    2, 2, 2, 2	/* the graphic ones */
};

/* an operator's arguments; a number in their place (the asm's carry of
 * ArgDependencies was lost there; here an error stops) */
Boolean OpArgDependencies(EvalParameters *ep)
{
    byte op = OSE_OP(ep->EP_opStack);

    if (op == OP_RANGE_SEPARATOR)
	return OpRangeSeparator(ep);
    if (op == OP_RANGE_INTERSECTION)
	return OpParserRangeIntersection(ep);
    if (ArgDependencies(ep, (word) opArgCountTable[op]))
	return TRUE;
    return ParserEvalPushArgument(ep, ESAT_NUMBER, 0);
}

/* ------------------------------------------------------------------ */
/* the dependency lists */

/* where in the chain the search is: the item locked (DP_dep) and the
 * one before it (DP_prev, the cell if DP_prevIsCell) */
typedef struct {
    DependencyParameters *DL_dp;
    VMFileHandle	DL_file;
    byte		*DL_block;	/* DP_dep locked, NULL if none */
    optr		DL_ref;
} DepList;

#define DEP_SIZE	3	/* Dependency: D_row word, D_column byte */
#define DLH_SIZE	4	/* DependencyListHeader */
/* DEPENDENCY_BLOCK_MAX_SIZE in the DOS16 sizes (the C header has padding) */
#define DEP_BLOCK_MAX_SIZE	(DLH_SIZE + 1000 * DEP_SIZE)

/* the DB item a chain link (item word, group word) names; 0 if none */
static DBGroupAndItem GetLink(const byte *p)
{
    if (!ParseGetWord(p + 2))
	return 0;
    return DBCombineGroupAndItem(ParseGetWord(p + 2), ParseGetWord(p));
}

static void SetLink(byte *p, DBGroupAndItem gi)
{
    ParseSetWord(p, DBItemFromGroupAndItem(gi));
    ParseSetWord(p + 2, DBGroupFromGroupAndItem(gi));
}

static word BlockSize(DepList *dl)
{
    return LMemGetChunkSize(dl->DL_ref);
}

static void LockDep(DepList *dl)
{
    dl->DL_block = DBLockGetRefUngrouped(dl->DL_file, dl->DL_dp->DP_dep,
					 &dl->DL_ref);
}

static void UnlockDep(DepList *dl)
{
    if (dl->DL_block) {
	DBUnlock(dl->DL_block);
	dl->DL_block = NULL;
    }
}

/*
 * The first block of the dependency list of the cell locked (DL_block
 * NULL if it has none); FALSE if there is no such cell.
 */
static Boolean LockFirstDepListBlock(DepList *dl, CommonParameters *cp,
				     word row, word column)
{
    CellFunctionParameters *cfp = cp->CP_cellParams;
    DependencyParameters *dp = dl->DL_dp;
    DBGroupAndItem gi;
    byte *cell;

    dl->DL_file = cfp->CFP_file;
    dl->DL_block = NULL;
    gi = CellGetDBItem(cfp, row, (byte) column);
    if (!gi)
	return FALSE;
    dp->DP_prevIsCell = 0xff;
    dp->DP_prev = gi;
    cell = DBLockUngrouped(dl->DL_file, gi);
    dp->DP_dep = GetLink(cell);
    CellUnlock(cell);
    if (dp->DP_dep)
	LockDep(dl);
    return TRUE;
}

/* on to the next block of the chain; FALSE (all as it was) at the end */
static Boolean LockNextDependencyBlock(DepList *dl)
{
    DependencyParameters *dp = dl->DL_dp;
    DBGroupAndItem next = GetLink(dl->DL_block);

    if (!next)
	return FALSE;
    dp->DP_prev = dp->DP_dep;
    dp->DP_prevIsCell = 0;
    UnlockDep(dl);
    dp->DP_dep = next;
    LockDep(dl);
    return TRUE;
}

/*
 * Look for (CP_row, CP_column) in the list: TRUE if there, *off its
 * offset in DL_block; else *off where it goes (in the block where the
 * search stopped).
 */
static Boolean FindDependencyEntry(DepList *dl, CommonParameters *cp,
				   word *off)
{
    word size, i, row;
    byte column = (byte) cp->CP_column;
    byte *e;

    for (;;) {
	size = BlockSize(dl);
	for (i = DLH_SIZE; i < size; i += DEP_SIZE) {
	    e = dl->DL_block + i;
	    row = ParseGetWord(e);
	    if (row < cp->CP_row)
		continue;
	    *off = i;
	    if (row > cp->CP_row || e[2] > column)
		return FALSE;
	    if (e[2] == column)
		return TRUE;
	}
	*off = size;
	if (size == DLH_SIZE || !LockNextDependencyBlock(dl))
	    return FALSE;
    }
}

/*
 * A new empty block linked in after DP_prev (the cell, as there is no
 * list yet); it becomes DP_dep.
 */
static void InsertDepListBlock(DepList *dl)
{
    DependencyParameters *dp = dl->DL_dp;
    DBGroupAndItem gi;
    byte *prev, *p;
    DBGroupAndItem next;

    gi = DBAllocUngrouped(dl->DL_file, DLH_SIZE);
    prev = DBLockUngrouped(dl->DL_file, dp->DP_prev);
    next = GetLink(prev);
    SetLink(prev, gi);
    DBDirty(prev);
    DBUnlock(prev);
    dp->DP_dep = gi;
    LockDep(dl);
    p = dl->DL_block;
    SetLink(p, next);
    DBDirty(p);
}

/*
 * The full block split in two, its second half in a new block after
 * it; *off (where an entry goes) moved into the half it falls in.
 */
static void SplitDepListBlock(DepList *dl, word *off)
{
    DependencyParameters *dp = dl->DL_dp;
    word oldSize = BlockSize(dl), newSize, moved;
    DBGroupAndItem gi;
    byte *p;

    newSize = (word) (((oldSize - DLH_SIZE) >> 1) + DLH_SIZE);
    gi = DBAllocUngrouped(dl->DL_file, newSize);
    p = DBLockUngrouped(dl->DL_file, gi);
    memcpy(p, dl->DL_block, DLH_SIZE);		/* its next: the old one's */
    SetLink(dl->DL_block, gi);
    moved = (word) (newSize - DLH_SIZE);
    memcpy(p + DLH_SIZE, dl->DL_block + oldSize - moved, moved);
    DBDirty(p);
    DBUnlock(p);
    DBDirty(dl->DL_block);
    UnlockDep(dl);
    oldSize = (word) (oldSize - moved);
    DBReAllocUngrouped(dl->DL_file, dp->DP_dep, oldSize);
    LockDep(dl);
    if (*off >= oldSize) {
	(void) LockNextDependencyBlock(dl);
	*off = (word) (*off - oldSize + DLH_SIZE);
    }
}

/* an entry for (CP_row, CP_column) at off (a block made if none) */
static void AddDependencyListEntry(DepList *dl, CommonParameters *cp,
				   word off)
{
    byte *e;

    if (!dl->DL_block) {
	InsertDepListBlock(dl);
	off = DLH_SIZE;
    } else if (BlockSize(dl) >= DEP_BLOCK_MAX_SIZE) {
	SplitDepListBlock(dl, &off);
    }
    UnlockDep(dl);
    DBInsertAtUngrouped(dl->DL_file, dl->DL_dp->DP_dep, off, DEP_SIZE);
    LockDep(dl);
    e = dl->DL_block + off;
    ParseSetWord(e, cp->CP_row);
    e[2] = (byte) cp->CP_column;
    DBDirty(dl->DL_block);
}

/*
 * The entry at off deleted (its block freed and unlinked if it was the
 * only one); TRUE if the list is empty now.  The block is unlocked.
 */
static Boolean DeleteDependencyEntry(DepList *dl, word off)
{
    DependencyParameters *dp = dl->DL_dp;
    DBGroupAndItem next;
    byte *prev;

    if (BlockSize(dl) - (DEP_SIZE + DLH_SIZE)) {
	UnlockDep(dl);
	DBDeleteAtUngrouped(dl->DL_file, dp->DP_dep, off, DEP_SIZE);
	return FALSE;
    }
    next = GetLink(dl->DL_block);
    UnlockDep(dl);
    DBFreeUngrouped(dl->DL_file, dp->DP_dep);
    prev = DBLockUngrouped(dl->DL_file, dp->DP_prev);
    SetLink(prev, next);
    DBDirty(prev);
    DBUnlock(prev);
    return !next && dp->DP_prevIsCell;
}

/* the callback with a cell: CT_CREATE_CELL or CT_EMPTY_CELL */
static byte CellCallback(CommonParameters *cp, CallbackType type, word row,
			 word column)
{
    C_CallbackStruct *cs = ParseCallbackBegin(cp, type);

    cs->C_u.CT_cc.row = row;
    cs->C_u.CT_cc.column = column;
    cs->C_u.CT_cc.errorOccurred = 0;
    cs->C_u.CT_cc.error = 0;
    ParseCallbackCall(cp);
    return CB_FLAG(cs->C_u.CT_cc.errorOccurred) ? cs->C_u.CT_cc.error : 0;
}

/* (CP_row, CP_column) into the dependency list of the cell (made if
 * needed) */
static byte AddSingleDependency(DependencyParameters *dp, word row,
				word column)
{
    CommonParameters *cp = &dp->DP_common;
    DepList dl;
    word off = DLH_SIZE;
    byte err;

    dl.DL_dp = dp;
    while (!LockFirstDepListBlock(&dl, cp, row, column)) {
	err = CellCallback(cp, CT_CREATE_CELL, row, column);
	if (err)
	    return err;
    }
    if (!dl.DL_block || !FindDependencyEntry(&dl, cp, &off))
	AddDependencyListEntry(&dl, cp, off);
    UnlockDep(&dl);
    return 0;
}

/*
 * (CP_row, CP_column) out of the dependency list of the cell; when the
 * list is empty, CT_EMPTY_CELL.  (When the entry was gone the asm left
 * the list locked.)
 */
static byte RemoveSingleDependency(DependencyParameters *dp, word row,
				   word column)
{
    CommonParameters *cp = &dp->DP_common;
    DepList dl;
    word off;

    dl.DL_dp = dp;
    if (!LockFirstDepListBlock(&dl, cp, row, column))
	return 0;
    if (dl.DL_block) {
	if (!FindDependencyEntry(&dl, cp, &off)) {
	    UnlockDep(&dl);
	    return 0;
	}
	if (!DeleteDependencyEntry(&dl, off))
	    return 0;
    }
    return CellCallback(cp, CT_EMPTY_CELL, row, column);
}

typedef byte DependencyRoutine(DependencyParameters *dp, word row,
			       word column);

/* ------------------------------------------------------------------ */
/* the entries of a dependency block */

/* every cell of the range */
static byte HandleRangeDependency(DependencyParameters *dp, const byte *data,
				  DependencyRoutine *routine)
{
    word top = ParseGetWord(data) & CRC_VALUE;
    word left = ParseGetWord(data + 2) & CRC_VALUE;
    word bottom = ParseGetWord(data + 4) & CRC_VALUE;
    word right = ParseGetWord(data + 6) & CRC_VALUE;
    word row, column;
    byte err;

    for (row = top; row <= bottom; row++)
	for (column = left; column <= right; column++) {
	    err = routine(dp, row, column);
	    if (err)
		return err;
	}
    return 0;
}

/* the cell CT_NAME_TO_CELL or CT_FUNCTION_TO_CELL gives (none: a
 * function's row 0) */
static byte HandleNameOrFunctionDependency(DependencyParameters *dp,
					   CallbackType type,
					   const byte *data,
					   DependencyRoutine *routine)
{
    CommonParameters *cp = &dp->DP_common;
    C_CallbackStruct *cs = ParseCallbackBegin(cp, type);
    word row, column;

    if (type == CT_NAME_TO_CELL) {
	cs->C_u.CT_ntc.nameToken = ParseGetWord(data);
	ParseCallbackCall(cp);
	row = cs->C_u.CT_ntc.row;
	column = cs->C_u.CT_ntc.column;
    } else {
	cs->C_u.CT_ftc.funcID = ParseGetWord(data);
	ParseCallbackCall(cp);
	row = cs->C_u.CT_ftc.row;
	column = cs->C_u.CT_ftc.column;
	if (!row)
	    return 0;
    }
    return routine(dp, row, column);
}

typedef struct {
    DependencyParameters *HBP_dp;
    DependencyRoutine	*HBP_routine;
} HandleBlockParams;

static byte _pascal HandleBlockCallback(EvalStackArgumentType type,
					byte *data, void *cbData)
{
    HandleBlockParams *hbp = cbData;

    if (type == ESAT_NAME)
	return HandleNameOrFunctionDependency(hbp->HBP_dp, CT_NAME_TO_CELL,
					      data, hbp->HBP_routine);
    if (type == ESAT_FUNCTION)
	return HandleNameOrFunctionDependency(hbp->HBP_dp,
					      CT_FUNCTION_TO_CELL, data,
					      hbp->HBP_routine);
    EC_ERROR_IF(!(type & ESAT_RANGE), ILLEGAL_DEPENDENCY_TYPE);
    return HandleRangeDependency(hbp->HBP_dp, data, hbp->HBP_routine);
}

/*
 * The callback for each entry of the dependency block: its type and
 * data; it returns 0 to go on or the error to stop with.
 */
byte _pascal ParserForeachPrecedent(MemHandle depBlock,
				    PCB(byte, callback,
					(EvalStackArgumentType, byte *,
					 void *)),
				    void *cbData)
{
    byte *p = MemLock(depBlock);
    word off = sizeof(DependencyBlock), end = ParseGetWord(p);
    byte err = 0;

    while (off != end) {
	err = callback(p[off], p + off + 1, cbData);
	if (err)
	    break;
	off = (word) (off + 1 + GetArgumentSize(p[off]));
    }
    MemUnlock(depBlock);
    return err;
}

static int HandleDependencyBlock(MemHandle depBlock,
				 CDependencyStruct *dps,
				 DependencyRoutine *routine)
{
    DependencyParameters *dp = &dps->DP_parameters;
    ParseCallbackContext ctx;
    HandleBlockParams hbp;

    ParseCallbackSetup(&dp->DP_common, &ctx, dps->DP_callbackPtr,
		       &dps->DP_callbackStruct, dp);
    hbp.HBP_dp = dp;
    hbp.HBP_routine = routine;
    return ParserForeachPrecedent(depBlock, HandleBlockCallback, &hbp);
}

/* the cell (CP_row, CP_column) into the lists of the block's cells */
int _pascal ParserAddDependencies(MemHandle depBlock,
				  CDependencyStruct *dps)
{
    return HandleDependencyBlock(depBlock, dps, AddSingleDependency);
}

/* and out of them */
int _pascal ParserRemoveDependencies(MemHandle depBlock,
				     CDependencyStruct *dps)
{
    return HandleDependencyBlock(depBlock, dps, RemoveSingleDependency);
}

/* the cell (CP_row, CP_column) into the list of the cell (row, column) */
int _pascal ParserAddSingleDependency(word row, word column,
				      CDependencyStruct *dps)
{
    DependencyParameters *dp = &dps->DP_parameters;
    ParseCallbackContext ctx;

    ParseCallbackSetup(&dp->DP_common, &ctx, dps->DP_callbackPtr,
		       &dps->DP_callbackStruct, dp);
    return AddSingleDependency(dp, row, column);
}

/* ------------------------------------------------------------------ */
/* the tokens of an expression */

/* past the data of the token (p at its data) */
byte *ParserPointToNextToken(ParserTokenType type, byte *p)
{
    EC_ERROR_IF(type > PARSER_TOKEN_OPERATOR, EVAL_ILLEGAL_PARSER_TOKEN);
    if (type == PARSER_TOKEN_STRING)
	p += ParseGetWord(p) * sizeof(TCHAR);
    return p + parserTokenSizeTable[type];
}

/* the callback for each token: its type and data */
void _pascal ParserForeachToken(byte *tokens,
				PCB(void, callback,
				    (ParserTokenType, byte *, void *)),
				void *cbData)
{
    ParserTokenType type;

    while ((type = *tokens++) != PARSER_TOKEN_END_OF_EXPRESSION) {
	callback(type, tokens, cbData);
	tokens = ParserPointToNextToken(type, tokens);
    }
}

/* the callback for each cell and name token */
void _pascal ParserForeachReference(byte *tokens,
				    PCB(void, callback,
					(ParserTokenType, byte *, void *)),
				    void *cbData)
{
    ParserTokenType type;

    while ((type = *tokens++) != PARSER_TOKEN_END_OF_EXPRESSION) {
	if (type == PARSER_TOKEN_CELL || type == PARSER_TOKEN_NAME)
	    callback(type, tokens, cbData);
	tokens = ParserPointToNextToken(type, tokens);
    }
}
