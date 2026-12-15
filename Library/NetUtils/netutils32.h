/*
 * netutils32.h -- the C interface of the network utilities library
 * (netutils.geo) for the Port32 libraries and drivers: HugeLMem, the
 * queues in an LMem block, random numbers.  The asm routines pass their
 * parameters and the carry flag in registers; here they are plain C
 * functions (the C stubs of hugelmemC.asm are the same functions).
 * CInclude/Internal/netutils.h has the constants and the original
 * comments.
 */
#ifndef _NETUTILS32_H_
#define _NETUTILS32_H_

#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <sem.h>

#define DEFAULT_MAX_BLOCK_NUMBER	(100)
#define FOREVER_WAIT	(0xffff)
#define NO_WAIT		(0x0000)
#define RESIZE_QUEUE	(0x0001)

typedef enum { QE_TIMEOUT = 0, QE_DEAD = 2, QE_TOO_BIG = 4 } QueueErrors;

typedef MemHandle HugeLMemHandle;

/* TRUE: an error (the Boolean the C stubs return; carry in the asm) */
extern HugeLMemHandle _pascal HugeLMemCreate(word maxBlocks, word minSize,
					     word maxSize);
extern void _pascal HugeLMemForceDestroy(HugeLMemHandle h);
extern Boolean _pascal HugeLMemDestroy(HugeLMemHandle h);
/* the block of the new chunk stays locked: HugeLMemUnlock it */
extern Boolean _pascal HugeLMemAllocLock(HugeLMemHandle h, word chunkSize,
					 word timeout, optr *newBuffer);
extern Boolean _pascal HugeLMemFree(optr chunk);
extern void * _pascal HugeLMemLock(MemHandle block);
extern void _pascal HugeLMemUnlock(MemHandle block);
extern Boolean _pascal HugeLMemReAlloc(optr chunk, word size);
/* callback(arg) when half of the HugeLMem is free, once */
extern void _pascal HugeLMemWaitFreeSpace(HugeLMemHandle h,
					  void (*callback)(word arg),
					  word arg);

/*
 * Queues of fixed-size elements in a chunk of an LMem block.  The two
 * phase enqueue and dequeue lock the queue's block (shared) and the queue
 * (its sync semaphore) and return the element's place; Unlock commits,
 * Abort gives up.  On failure they return NULL with the QueueErrors value
 * in *error and nothing locked.
 */
/* the queue's chunk, 0 on error; initLength 0: 2 (and maxLength + 2) */
extern ChunkHandle _pascal QueueLMemCreate(MemHandle block, word eltSize,
					   byte initLength, word maxLength);
extern void _pascal QueueLMemDestroy(optr queue);
extern void _pascal QueueMarkAsDead(optr queue);
extern void * _pascal QueueEnqueueLock(optr queue, word timeout,
				       word *error);
extern void _pascal QueueEnqueueUnlock(optr queue);
extern void _pascal QueueAbortEnqueue(optr queue);
extern void * _pascal QueueDequeueLock(optr queue, word timeout,
				       word *error);
extern void _pascal QueueDequeueUnlock(optr queue);
extern void _pascal QueueAbortDequeue(optr queue);
extern void _pascal QueueNumEnqueues(optr queue, word *enqueued,
				     word *capacity);
/* callback(element, arg) for each queued element, TRUE stops */
extern void _pascal QueueEnum(optr queue,
			      Boolean (*callback)(void *element, word arg),
			      word arg);

extern long _pascal NetGenerateRandom32(void);
extern int _pascal NetGenerateRandom8(int limit);

#endif
