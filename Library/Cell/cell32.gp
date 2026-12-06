#
# The cell library (cell.lib) in C, beside the asm (cell.gp for the
# 16-bit build).  The entries keep the numbers of cell.gp: the asm had a
# far routine (CellLock, ...) and a C stub (CELLLOCK, ...); on Port32
# both are the C routine of CInclude/cell.h, exported under the asm's
# names ("as").  CellLockGetRef had only the C stub.
#
name cell.lib

library geos

type	library, single

longname	"Cell Library"
tokenchars	"CELL"
tokenid		0

entry CellEntry

export	CellReplace
export	CellGetDBItem
export	CellLock
export	CellGetExtent
export	RangeExists
export	RangeInsert
export	RangeSort
export	RangeEnum
export	RowGetFlags
export	RowSetFlags

export	CellLock as CELLLOCK
export	CellReplace as CELLREPLACE
export	CellLockGetRef as CELLLOCKGETREF
export	RowGetFlags as ROWGETFLAGS
export	RowSetFlags as ROWSETFLAGS
export	RangeExists as RANGEEXISTS
export	RangeEnum as RANGEENUM
