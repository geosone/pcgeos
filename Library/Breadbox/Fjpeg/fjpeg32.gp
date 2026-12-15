##############################################################################
#
# fjpeg32.gp -- the Fast JPEG decompression library (fjpeg.lib, NewDeal) in
# C (Port32/ABI.md): the parameters of fjpeg.gp for gpgeode.  The 16-bit
# build keeps fjpeg.gp.  The entries have the C names, in the order of
# fjpeg.gp.
#
##############################################################################
name fjpeg.lib
longname "Fast JPEG Decomp Lib"
tokenchars "FJPG"
tokenid 16474
type library, single

entry FJPEGENTRY

library geos
library ui
library ansic

export fjpeg_create_decompress
export fjpeg_stdio_src
export fjpeg_read_header
export fjpeg_start_decompress
export fjpeg_read_scanlines
export fjpeg_destroy_decompress
export fjpeg_smallocarr
export fjpeg_smfree
incminor
export fjpeg_init_loadProgress
