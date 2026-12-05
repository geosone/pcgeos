/*
 * floatConstants.c -- after floatConstants.asm: File containing routines
 * that place commonly used numeric constants on the floating point
 * stack.  The GEOS-80 tables of the asm, converted by PushFPNum.
 */
#include "fpstack.h"

static const FloatNum table0      = {0, 0, 0, 0,      0};
static const FloatNum tablePoint5 = {0, 0, 0, 0x8000, 0x3ffe};
static const FloatNum table1      = {0, 0, 0, 0x8000, 0x3fff};
static const FloatNum table2      = {0, 0, 0, 0x8000, 0x4000};
static const FloatNum table5      = {0, 0, 0, 0xa000, 0x4001};
static const FloatNum table10     = {0, 0, 0, 0xa000, 0x4002};
static const FloatNum table3600   = {0, 0, 0, 0xe100, 0x400a};
static const FloatNum table86400  = {0, 0, 0, 0xa8c0, 0x400f};
static const FloatNum tableErr    = {0, 0, 0, 0xc000, 0x7fff};  /* FP_NAN */

void FloatMinus16382(void)        { FloatDwordToFloat(-16382); }
void _pascal FloatMinus1(void)    { Float1(); FloatNegate(); }
void _pascal FloatMinusPoint5(void) { FloatPoint5(); FloatNegate(); }
void _pascal Float0(void)         { PushFPNum(&table0); }
void _pascal FloatPoint5(void)    { PushFPNum(&tablePoint5); }
void _pascal Float1(void)         { PushFPNum(&table1); }
void _pascal Float2(void)         { PushFPNum(&table2); }
void _pascal Float5(void)         { PushFPNum(&table5); }
void _pascal Float10(void)        { PushFPNum(&table10); }
void _pascal Float16384(void)     { FloatDwordToFloat(16384); }
void _pascal Float3600(void)      { PushFPNum(&table3600); }
void _pascal Float86400(void)     { PushFPNum(&table86400); }

/* FloatErr: push the error number (a NaN) */
void FloatErr(void)               { PushFPNum(&tableErr); }
