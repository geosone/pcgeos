# The IrLMP library (irlmp.geo) in C, beside the asm.  irlmp32.gp has the
# parameters; the 16-bit build keeps irlmp.gp.  The exports are in the
# order of the entries tests call them by (Port32/ABI.md 13hz).
name irlmp.lib

type library, single

longname "IrLMP Library"
tokenchars "ILMP"
tokenid 0

library geos
library ui
library ansic

entry IrlmpLibraryEntry

nosort

export IrdbOpenDatabase
export IrdbCloseDatabase
export IrdbCreateEntry
export IrdbDeleteEntry
export IrdbAddAttribute
