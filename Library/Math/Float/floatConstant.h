/*
 * floatConstant.h -- after floatConstant.def: the constants of the module
 * that the port has, the fatal errors and the block of a thread's float
 * stack (FloatStackVars, geode build).
 */
#ifndef H_FLOATCONSTANT
#define H_FLOATCONSTANT

#include "fpstack.h"

#define NUM_DEC_DIGITS_IN_32_BITS 10
#define BIAS 0x3fff

#ifndef FP_STANDALONE

#include "../mathConstants.h"

/* enum FatalErrors, after those of mathConstants.def */
enum {
    FLOAT_TOO_MANY_CALLS_TO_INIT = MATH_CONSTANTS_ERRORS_END,
    FLOAT_TOO_MANY_CALLS_TO_EXIT,
    FLOAT_INIT_SIZE_MUST_BE_MULTIPLE_OF_FLOAT_SIZE,
    FLOAT_INIT_SIZE_TOO_SMALL,
    FLOAT_INIT_HAS_NOT_BEEN_CALLED_FOR_THIS_THREAD,
    FLOAT_BAD_STACK_SEGMENT,
    FLOAT_BAD_STACK_BOTTOM,
    FLOAT_BAD_STACK_TOP,
    FLOAT_BAD_FLAGS,
    FLOAT_BAD_ARGUMENT,
    FLOAT_WRONG_NUMBER_OF_ITEMS_ON_STACK,
    FLOAT_INSUFFICIENT_ARGUMENTS_ON_STACK,
    FLOAT_BAD_STACK_FRAME,
    FLOAT_STACK_UNDERFLOW,
    FLOAT_STACK_OVERFLOW,
    FLOAT_BAD_PTR,
    FLOAT_BAD_DECIMAL_EXPONENT,
    FLOAT_BAD_SIGNIFICANT_DIGITS,
    FLOAT_BAD_DECIMAL_DIGITS,
    FLOAT_ASSERTION_FAILED,
    FLOAT_BAD_STACK_POINTER,
    FLOAT_BAD_HEADER,
    FLOAT_BAD_TRAILER,
    FLOAT_POSITIVE_NUMBER_EXPECTED,
    FLOAT_BAD_DATE,
    FLOAT_BAD_TIME,
    FLOAT_BAD_DATE_PARAMS,
    FLOAT_BAD_TIME_PARAMS,
    FORMAT_BAD_PRE_DEF_TOKEN,
    POINTER_SEGMENT_NOT_SAME_AS_STACK_FRAME
};

/*
 * FloatStackVars, Port32 layout: the asm kept byte offsets of the top and
 * the bottom of a stack that grew downward from the end of the block;
 * here the numbers follow the header from the bottom up and the header
 * counts them.  FSV_tempSpace is not needed.
 */
typedef struct {
    word           FSV_depth;       /* numbers on the stack */
    word           FSV_size;        /* numbers the block holds */
    MemHandle      FSV_handle;      /* this block */
    ThreadHandle   FSV_thread;      /* the thread owning this stack */
    FloatStackType FSV_stackType;   /* GROW, WRAP, ERROR */
    word           FSV_status;      /* flags of the last comparison */
    FloatNum       FSV_randomX;     /* random number state (FloatRandom) */
    FpValue        FSV_stack[1];    /* FSV_size numbers, top last */
} FloatStackVars;

FloatStackVars *FpVars(void);

#endif /* FP_STANDALONE */

#endif /* H_FLOATCONSTANT */
