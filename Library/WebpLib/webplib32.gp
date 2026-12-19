##############################################################################
#
# webplib32.gp -- the WebP library (webplib.lib) in C (Port32/ABI.md): the
# parameters of webplib.gp for gpgeode.  The 16-bit build keeps webplib.gp,
# whose entries are the Pascal names; here they have the C names, in the
# order of webplib.gp.  The code resources of webplib.gp (segments of the
# 16-bit build) have no meaning here.
#
##############################################################################
name webplib.lib
longname "WebP Library"
tokenchars "WEBP"
tokenid 0

type	library, single

library	geos
library	ansic

export WebPImportBegin
export WebPImportNext
export WebPImportDestroy
