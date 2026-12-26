##############################################################################
#
# filedd32.gp -- the File Data Driver (filedd.drvr) in C (Port32/ABI.md 13gl):
# the parameters of filedd.gp for gpgeode.  The 16-bit build keeps filedd.gp.
#
##############################################################################
name filedd.drvr

type driver, single

library geos
library ansic
library mailbox

longname "File Data Driver"
tokenchars "MBDD"
tokenid 0
