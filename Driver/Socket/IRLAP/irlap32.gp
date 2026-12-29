##############################################################################
#
# irlap32.gp -- the IRLAP socket driver (irlap.drvr) in C (Port32/ABI.md
# 13ig): the parameters of irlap.gp for gpgeode.  The 16-bit build keeps
# irlap.gp.  Stage 1: the wire layer, the event tables and the dispatch; no
# serial driver and no socket functions yet.
#
##############################################################################

name irlap.drvr

type driver, single

library geos
library ansic
library netutils
library ui

longname "IRLAP Driver"
tokenchars "SKDR"
tokenid 0
