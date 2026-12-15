/* hugelmemInt.h -- the HugeLMem map and data blocks (hugelmem.def) */
#ifndef _HUGELMEMINT_H_
#define _HUGELMEMINT_H_
#include "netutils32.h"

typedef struct {
    MemHandle	HLMBE_block;		/* 0: not allocated */
    word	HLMBE_blockSize;	/* what is allocated in it */
    word	HLMBE_numChunks;
} HugeLMemBlockEntry;

#define HLMS_DESTROYED	0x0001

typedef struct {
    MemHandle	HLMM_handle;
    word	HLMM_maxNumBlock;
    word	HLMM_minOptimalSize;
    word	HLMM_maxOptimalSize;
    MemHandle	HLMM_dynamicStorage;	/* LMem block with the callbacks */
    ChunkHandle	HLMM_callbackArray;
    SemaphoreHandle HLMM_blockSem;
    word	HLMM_waiters;
    word	HLMM_status;
    word	HLMM_chunkCount;
    word	HLMM_numEmptyBlock;
    word	HLMM_numAllocatedBlock;
    HugeLMemBlockEntry HLMM_blockTable[1];
} HugeLMemMap;

typedef struct {
    LMemBlockHeader	HLMDBH_lmem;
    MemHandle		HLMDBH_hugelmem;
} HugeLMemDataBlockHeader;

typedef struct {
    void	(*FSCS_callback)(word arg);
    word	FSCS_arg1;
} FreeSpaceCallbackStruct;

#endif
