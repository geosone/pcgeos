/*
 * mathGlobals.h -- after mathGlobals.def: the library's routines and
 * variables that are global but not in CInclude/math.h.  Geode build.
 */
#ifndef H_MATHGLOBALS
#define H_MATHGLOBALS

#include <geos.h>
#include <math.h>

/* Float/floatVariable.c */
extern word stackHanOffset;         /* thread-private words of the handle */

/* Float/floatStack.c */
extern void _pascal FloatSetStackSize(word size);

/* Float/floatFixed.c */
extern sword _pascal FloatCompPtr(FloatNum *dssi, FloatNum *esdi);

/* Float/floatLow.c */
extern word _pascal FloatFSTSW(void);

#endif /* H_MATHGLOBALS */
