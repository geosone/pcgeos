##############################################################################
#
# standalone32.gp -- the Standalone network driver (standal.drvr) in C
# (Port32/ABI.md 13fx): the parameters of standalone.gp for gpgeode.  The
# 16-bit build keeps standalone.gp.  The strategy is the driver table's.
#
##############################################################################
name standal.drvr

type	driver, single, system

library geos
# (Port32: the C library of the port; ABI.md section 13bf)
library ansic
library net

longname	"Standalone Network Driver"
tokenchars	"SAND"
tokenid		0
