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

/* Run the ghal_cleanup functions (Common/ghal_cleanup.c): last added
 * first, each once; returns how many ran.  The backends call it at
 * ghal_exit, after a fault no handler took and at exit. */
int  ghal_cleanup_run(void);
/* nonzero while a ghal_cleanup function is registered */
int  ghal_cleanup_pending(void);

#endif /* GHAL_INTERNAL_H */
