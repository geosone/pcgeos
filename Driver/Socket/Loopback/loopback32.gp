##############################################################################
#
# loopback32.gp -- the loopback socket driver (loopback.drvr) in C
# (Port32/ABI.md): the parameters of loopback.gp for gpgeode.  The 16-bit
# build keeps loopback.gp.  The strategy is the driver table's.
#
##############################################################################
name loopback.drvr

type driver, single

library geos
library netutils
library ui
library config

longname "Loopback driver"
tokenchars "SKDR"
tokenid 0
