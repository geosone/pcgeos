/*
 * mathConstants.h -- after mathConstants.def: the constants of the math
 * library that the port has.  The thread list and the routines of the
 * coprocessor libraries are not (Port32 has no coprocessor libraries,
 * Port32/ABI.md 13bg).
 */
#ifndef H_MATHCONSTANTS
#define H_MATHCONSTANTS

#define FLOAT_STACK_TYPE_BOUND  3       /* FLOAT_STACK_ERROR + 1 */
#define FLOAT_STACK_GROW_AMOUNT 20

/* enum FatalErrors: those of mathConstants.def first, then the ones of
 * Float/floatConstant.def (floatConstant.h), as in the float module */
enum {
    FLOAT_FORMAT_BAD_FORMAT_INFO_STRUC,
    FLOAT_FORMAT_ZERO_OFFSET_EXPECTED,
    BAD_NUMBER_OF_ENTRY_POINTS,
    COPROCESSOR_BAD_EXIT,
    NO_THREAD_LIST_SEMAFORE,
    BAD_HARDWARE_EXIT,
    BAD_FLOAT_STACK_TYPE,
    TOO_MANY_CLIENT_THREADS,
    FLOAT_STACK_SIZE_TOO_LARGE,
    FLOAT_RESIZE_TOO_SMALL_TO_HOLD_CURRENT_STACK_ELEMENTS,
    FLOAT_CALL_TO_SET_STACK_SIZE_BEFORE_CALL_TO_FLOAT_INIT,
    FLOAT_FORMAT_BAD_PARAMS,
    FLOAT_FORMAT_BAD_ENTRY_SIGNATURE,
    FLOAT_FORMAT_BAD_PRE_DEF_TOKEN,
    FLOAT_FORMAT_BAD_USER_DEF_TOKEN,
    FLOAT_FORMAT_BAD_FORMAT_ARRAY,
    FLOAT_FORMAT_BAD_FORMAT_ENTRY,
    FLOAT_FORMAT_BAD_FORMAT_LIST,
    FLOAT_FORMAT_ASSERTION_FAILED,
    FLOAT_FORMAT_OBJECT_ERROR,
    NOT_DGROUP,
    MATH_CONSTANTS_ERRORS_END
};

#endif /* H_MATHCONSTANTS */
