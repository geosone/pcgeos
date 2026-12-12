/*
 * ghal_internal.h -- what the parts of the GHAL use among themselves; not
 * for its users.
 */
#ifndef GHAL_INTERNAL_H
#define GHAL_INTERNAL_H

#include "ghal.h"

/* Run the handlers attached to a source other than GHAL_IRQ_TICK, as an
 * interrupt: inside ghal_crit, ghal_irq_active() true.  Not inside
 * ghal_crit or a handler (dos32: may be called inside, it nests). */
void ghal_irq_raise(int source);

/* The modules the ELF loader holds, with their load addresses, to
 * stderr (a fatal error's backtrace, GEOS_FATAL_ABORT). */
void ghal_module_debug_print(void);

/* dos32: fn runs when the GHAL cleans up, at exit and after a fatal
 * fault, before the interrupts are given back (the display back to text
 * mode, ...).  Up to eight; each may run more than once. */
void ghal_dos32_at_cleanup(void (*fn)(void));

#endif /* GHAL_INTERNAL_H */
