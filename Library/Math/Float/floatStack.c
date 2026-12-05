/*
 * floatStack.c -- after floatStack.asm: the floating point stack of a
 * thread (FloatInit, FloatExit, FloatSetStackSize) and the access to the
 * mantissa words.  The routines on the stack are in the float*.c files of
 * their asm files.
 *
 * The geode keeps the asm's design: FloatInit allocates a block for the
 * calling thread (FloatStackVars and the numbers), keeps its handle in
 * thread-private words (two words, the handle has 32 bits) and links the
 * thread's previous stack through the block's other info; FloatExit frees
 * it and makes the previous one current again.  The block does not move
 * except through MemReAlloc (Port32/ABI.md 8), so it is dereferenced on
 * every access.
 *
 * FP_STANDALONE: no kernel, one fixed stack per host thread.
 */
#include <string.h>
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <heap.h>
#include <thread.h>
#include <timedate.h>
#include <ec.h>
#include "floatConstant.h"
#include "../mathGlobals.h"
#endif

/* --- the mantissa words --- */

uint64_t FpMant(const FloatNum *n)
{
    return ((uint64_t)n->F_mantissa_wd3 << 48) |
           ((uint64_t)n->F_mantissa_wd2 << 32) |
           ((uint64_t)n->F_mantissa_wd1 << 16) | n->F_mantissa_wd0;
}

void FpSetMant(FloatNum *n, uint64_t m)
{
    n->F_mantissa_wd3 = (word)(m >> 48);
    n->F_mantissa_wd2 = (word)(m >> 32);
    n->F_mantissa_wd1 = (word)(m >> 16);
    n->F_mantissa_wd0 = (word)m;
}

/* FloatIsNoNANCommon: 1 if the exponent is not 7fff (no error code) */
int FpIsNoNANNum(const FloatNum *n)
{
    return (n->F_exponent & 0x7fff) != 0x7fff;
}

typedef char FloatNumIs10Bytes[sizeof(FloatNum) == 10 ? 1 : -1];

/* what an empty stack gives: an error code */
static FpValue FpNaN(void)
{
    FpValue n;
    n.F_mantissa_wd3 = 0xc000;
    n.F_mantissa_wd2 = n.F_mantissa_wd1 = n.F_mantissa_wd0 = 0;
    n.F_exponent = 0x7fff;
    return n;
}

#ifdef FP_STANDALONE

/* --- the stack without a kernel --- */

#define FP_STACK_MAX 64

/* one float stack per thread, as in GEOS; dos32 has a single thread */
#if defined(__WATCOMC__)
#define FP_THREAD_LOCAL
#else
#define FP_THREAD_LOCAL _Thread_local
#endif

static FP_THREAD_LOCAL FpValue fpStack[FP_STACK_MAX];
static FP_THREAD_LOCAL int fpSP;
static FP_THREAD_LOCAL word fpStatus;
static FP_THREAD_LOCAL FloatNum fpRandomX;

void FpReset(void) { fpSP = 0; }
int  FpDepth(void) { return fpSP; }

int FloatPushValue(FpValue x)
{
    if (fpSP >= FP_STACK_MAX)
        return 0;
    fpStack[fpSP++] = x;
    return 1;
}

FpValue FloatPopValue(void)
{
    if (fpSP <= 0)
        return FpNaN();
    return fpStack[--fpSP];
}

FpValue *FpElement(int n)
{
    return (n >= 1 && n <= fpSP) ? &fpStack[fpSP - n] : NULL;
}

void FpSetStatus(word status) { fpStatus = status; }
word FpGetStatus(void)        { return fpStatus; }
FloatNum *FpRandomX(void)     { return &fpRandomX; }

#else  /* the geode */

static MemHandle GetStackHan(void)
{
    word *w;
    if (!stackHanOffset)
        return 0;
    w = ThreadPrivData(stackHanOffset);
    return (MemHandle)w[0] | ((MemHandle)w[1] << 16);
}

static void SetStackHan(MemHandle han)
{
    word *w = ThreadPrivData(stackHanOffset);
    w[0] = (word)han;
    w[1] = (word)(han >> 16);
}

FloatStackVars *FpVars(void)
{
    MemHandle han = GetStackHan();
    if (!han) {
        EC_ERROR(FLOAT_INIT_HAS_NOT_BEEN_CALLED_FOR_THIS_THREAD);
        return NULL;
    }
    return (FloatStackVars *)MemDeref(han);
}

/* move count numbers from stack[from] down to stack[0] */
static void MoveDown(FpValue *stack, word from, word count)
{
    word i;
    for (i = 0; i < count; i++)
        stack[i] = stack[from + i];
}

static word BlockSize(word elements)
{
    return (word)(sizeof(FloatStackVars) + (dword)elements * sizeof(FpValue));
}

void FpReset(void)
{
    FloatStackVars *v = FpVars();
    if (v)
        v->FSV_depth = 0;
}

int FpDepth(void)
{
    FloatStackVars *v = FpVars();
    return v ? v->FSV_depth : 0;
}

/* CheckOverflow: room for one more number */
static FloatStackVars *CheckOverflow(void)
{
    FloatStackVars *v = FpVars();
    if (!v)
        return NULL;
    if (v->FSV_depth < v->FSV_size)
        return v;
    switch (v->FSV_stackType) {
    case FLOAT_STACK_GROW:
        FloatSetStackSize((word)(v->FSV_size + FLOAT_STACK_GROW_AMOUNT));
        v = FpVars();
        if (v->FSV_depth < v->FSV_size)
            return v;
        break;
    case FLOAT_STACK_WRAP: {
        /* keep the upper half, the lower half falls off the bottom */
        word keep = (word)(v->FSV_depth / 2);
        MoveDown(v->FSV_stack, (word)(v->FSV_depth - keep), keep);
        v->FSV_depth = keep;
        return v;
    }
    default:
        break;
    }
    EC_ERROR(FLOAT_STACK_OVERFLOW);
    return NULL;
}

int FloatPushValue(FpValue x)
{
    FloatStackVars *v = CheckOverflow();
    if (!v)
        return 0;
    v->FSV_stack[v->FSV_depth++] = x;
    return 1;
}

FpValue FloatPopValue(void)
{
    FloatStackVars *v = FpVars();
    if (!v || v->FSV_depth == 0) {
        EC_ERROR(FLOAT_STACK_UNDERFLOW);
        return FpNaN();
    }
    return v->FSV_stack[--v->FSV_depth];
}

FpValue *FpElement(int n)
{
    FloatStackVars *v = FpVars();
    if (!v || n < 1 || n > v->FSV_depth)
        return NULL;
    return &v->FSV_stack[v->FSV_depth - n];
}

void FpSetStatus(word status)
{
    FloatStackVars *v = FpVars();
    if (v)
        v->FSV_status = status;
}

word FpGetStatus(void)
{
    FloatStackVars *v = FpVars();
    return v ? v->FSV_status : 0;
}

FloatNum *FpRandomX(void)
{
    FloatStackVars *v = FpVars();
    return v ? &v->FSV_randomX : NULL;
}

/* InitRandomNumber: X in [2^32, 2^33) from the registers of
 * TimerGetDateAndTime (ax = year, bx = month and day, cx = day of the
 * week and hours, dx = minutes and seconds) */
static void InitRandomNumber(FloatStackVars *v)
{
    TimerDateAndTime t;
    TimerGetDateAndTime(&t);
    v->FSV_randomX.F_exponent = 0x3fff + 32;
    v->FSV_randomX.F_mantissa_wd3 =
        (word)(t.TDAT_minutes | (t.TDAT_seconds << 8) | 0x8000);
    v->FSV_randomX.F_mantissa_wd2 =
        (word)(t.TDAT_dayOfWeek | (t.TDAT_hours << 8));
    v->FSV_randomX.F_mantissa_wd1 = (word)(t.TDAT_month | (t.TDAT_day << 8));
    v->FSV_randomX.F_mantissa_wd0 = t.TDAT_year;
}

void _pascal FloatInit(word stackSize, FloatStackType stackType)
{
    MemHandle han, old;
    FloatStackVars *v;
    ThreadHandle self = (ThreadHandle)ThreadGetInfo(0, TGIT_THREAD_HANDLE);

    EC_ERROR_IF(stackSize < FP_MIN_STACK_ELEMENTS, FLOAT_INIT_SIZE_TOO_SMALL);
    EC_ERROR_IF(stackType > FLOAT_STACK_ERROR, BAD_FLOAT_STACK_TYPE);
    han = MemAlloc(BlockSize(stackSize), HF_SWAPABLE | HF_SHARABLE,
                   HAF_ZERO_INIT);
    if (!han)
        return;
    v = (FloatStackVars *)MemDeref(han);
    v->FSV_size = stackSize;
    v->FSV_depth = 0;
    v->FSV_handle = han;
    v->FSV_thread = self;
    v->FSV_stackType = stackType;
    InitRandomNumber(v);

    /* link the previous stack of this thread, if it is one */
    old = GetStackHan();
    SetStackHan(han);
    if (old) {
        FloatStackVars *ov = (FloatStackVars *)MemDeref(old);
        if (ov->FSV_thread != self)
            old = 0;
    }
    (void)MemModifyOtherInfo(han, old);
}

void _pascal FloatExit(void)
{
    MemHandle han = GetStackHan();
    MemHandle prev;
    if (!han) {
        EC_ERROR(FLOAT_TOO_MANY_CALLS_TO_EXIT);
        return;
    }
    prev = (MemHandle)MemGetInfo(han, MGIT_OTHER_INFO);
    MemFree(han);
    SetStackHan(prev);
}

void _pascal FloatSetStackSize(word size)
{
    MemHandle han = GetStackHan();
    FloatStackVars *v;
    if (!han) {
        EC_ERROR(FLOAT_CALL_TO_SET_STACK_SIZE_BEFORE_CALL_TO_FLOAT_INIT);
        return;
    }
    v = (FloatStackVars *)MemDeref(han);
    EC_ERROR_IF(size < FP_MIN_STACK_ELEMENTS, FLOAT_INIT_SIZE_TOO_SMALL);
    EC_ERROR_IF(size < v->FSV_depth,
                FLOAT_RESIZE_TOO_SMALL_TO_HOLD_CURRENT_STACK_ELEMENTS);
    if (size < v->FSV_depth) {
        /* the asm kept the top numbers: drop the bottom ones */
        MoveDown(v->FSV_stack, (word)(v->FSV_depth - size), size);
        v->FSV_depth = size;
    }
    if (size == v->FSV_size)
        return;
    if (!MemReAlloc(han, BlockSize(size), 0))
        return;
    v = (FloatStackVars *)MemDeref(han);
    v->FSV_size = size;
}

#endif

/* FloatIncSP: drop count numbers (the asm moved the stack pointer) */
void FloatIncSP(int count)
{
    while (count-- > 0)
        (void)FloatPopValue();
}

FpValue FloatTopValue(void)
{
    FpValue *p = FpElement(1);
#ifndef FP_STANDALONE
    EC_ERROR_IF(!p, FLOAT_STACK_UNDERFLOW);
#endif
    return p ? *p : FpNaN();
}
