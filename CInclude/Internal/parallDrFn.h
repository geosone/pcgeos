/*
 * parallDrFn.h -- the functions of the parallel port driver (the C form
 * of Include/Internal/parallDr.def), for the callers of its strategy
 * routine (geosdriver.h): the spooler (Library/Spool/Process/
 * processParallel.c).  The types of the ports are in CInclude/
 * parallDr.h; this header is not named parallDr.h so that it does not
 * hide that one where CInclude/Internal comes first in the include
 * path.
 *
 * The register use is that of parallDr.def: the unit in DR_bx.
 */
#ifndef PARALLDRFN_H
#define PARALLDRFN_H

#include <Internal/streamDr.h>

/* ParallelFunction: after the last StreamFunction (DR_STREAM_QUERY) */
#define DR_PARALLEL_MASK_ERROR		34	/* ax: ParallelError to
						 * ignore */
#define DR_PARALLEL_QUERY		36	/* ax back: non-zero if off
						 * line or busy */
#define DR_PARALLEL_TIMEOUT		38	/* ax: seconds */
#define DR_PARALLEL_RESTART		40	/* ax: resend the byte */
#define DR_PARALLEL_VERIFY		42	/* ax back: ParallelError */
#define DR_PARALLEL_SET_INTERRUPT	44	/* al: level, 0: thread */
#define DR_PARALLEL_STAT_PORT		46

/* ParallelError (the record of parallDr.def) */
/* the parallel driver's StreamError (parallDr.h defines it wrongly, as
 * "= ...") */
#undef STREAM_INTERRUPT_TAKEN
#define STREAM_INTERRUPT_TAKEN	STREAM_FIRST_DEV_ERROR

#define PE_FATAL	0x0200
#define PE_TIMEOUT	0x0100
#define PE_NOPAPER	0x0020
#define PE_OFFLINE	0x0010
#define PE_ERROR	0x0008

#endif /* PARALLDRFN_H */
