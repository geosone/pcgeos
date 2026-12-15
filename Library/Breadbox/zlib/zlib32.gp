##############################################################################
#
# zlib32.gp -- the zlib compression library (zlib.lib, Breadbox) in C
# (Port32/ABI.md): the parameters of zlib.gp for gpgeode.  The 16-bit
# build keeps zlib.gp, whose entries are the Pascal names of the C
# functions (DEFLATEINIT_ ...); here they have the C names, in the order of
# zlib.gp.
#
##############################################################################
name zlib.lib
longname "zlib compression library"
tokenchars "zlib"
tokenid 16424
type	library, single

library	geos
library	ansic

export	adler32
export	compress
export	crc32
export	deflate
export	deflateCopy
export	deflateEnd
export	deflateInit2_
export	deflateInit_
export	deflateParams
export	deflateReset
export	deflateSetDictionary
export	gzclose
export	gzdopen
export	gzerror
export	gzflush
export	gzopen
export	gzread
export	gzwrite
export	inflate
export	inflateEnd
export	inflateInit2_
export	inflateInit_
export	inflateReset
export	inflateSetDictionary
export	inflateSync
export	uncompress
export	zlibVersion
