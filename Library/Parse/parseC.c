/*
 * parseC.c -- after parseC.asm: the callbacks to C.
 *
 * The asm called CP_callback, a far routine taking the CallbackType in
 * al and its data in registers; the C stubs (PARSERPARSESTRING...) put
 * their own routine there, which filled the C_CallbackStruct of the C
 * structure (CParserStruct...), called the C callback with it and
 * returned its results in registers.  Here the entries are the C
 * routines: CP_callback points to a ParseCallbackContext on the entry's
 * stack, and the routines that call back fill the C_CallbackStruct
 * themselves.  The C stubs' names are exported for the same routines
 * (parse32.gp).
 */
#include "parseInt.h"

/* point CP_callback to the context of the C callback and its structure */
void ParseCallbackSetup(CommonParameters *cp, ParseCallbackContext *ctx,
			PCB(void, cb, (C_CallbackStruct *)),
			C_CallbackStruct *cs, void *params)
{
    ctx->PCC_callback = cb;
    ctx->PCC_struct = cs;
    cs->C_params.CE_params = params;
    cp->CP_callback = ctx;
}

/* the structure of the callback, its type set */
C_CallbackStruct *ParseCallbackBegin(CommonParameters *cp, CallbackType type)
{
    ParseCallbackContext *ctx = cp->CP_callback;

    EC_ERROR_IF(!ctx || !ctx->PCC_struct, PARSE_PASSED_OFFSET_PAST_END_OF_BLOCK);
    ctx->PCC_struct->C_callbackType = type;
    return ctx->PCC_struct;
}

/* call the callback with it */
void ParseCallbackCall(CommonParameters *cp)
{
    ParseCallbackContext *ctx = cp->CP_callback;

    ctx->PCC_callback(ctx->PCC_struct);
}
