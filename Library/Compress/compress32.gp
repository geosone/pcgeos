#
# The compression library (compress.lib) in C, beside the asm
# (compress.gp for the 16-bit build): CompressDecompress over the PKWARE
# Data Compression Library (implode.c, explode.c).
#
# Entry 0 is CompressDecompress, as in compress.gp (its C stub
# COMPRESSDECOMPRESS there); clients that load the library take it with
# ProcGetLibraryEntry(lib, 0).  Entry 1 is the same routine under the
# asm's name.  No entry routine: the state of a call is its own
# (Port32/ABI.md section 13bd).
#
name compress.lib

longname	"PKware Compression Library"
tokenchars	"CMPL"
tokenid		0

type	library, single

library	geos

export	CompressDecompress
export	CompressDecompress as COMPRESSDECOMPRESS
