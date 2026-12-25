# The Port32 parameters of the hash library (hash.lib).  The 16-bit build
# exports the register routines (HashTableCreate with *ds:si and the
# registers) and the C stubs under upper case names; the C API of
# CInclude/hash.h is here the exports under their C names, the mini heap
# routines on optrs (hHeap.goc).
name	hash.lib
type	library,single
longname	"Hash Library"
tokenchars	"hemp"
tokenid		0
library	geos
library	ansic
export HashTableCreate
export HashTableAdd
export HashTableRemove
export HashTableLookup
export HashTableHash
export HashTableResize
export MiniHeapCreate
export MHAlloc
export MHFree
export MHMarkFree
export MHRestoreFree
export ECCheckMiniHeap
export ECCheckChunklet
export ECCheckUsedChunklet
export ECCheckHashTable
