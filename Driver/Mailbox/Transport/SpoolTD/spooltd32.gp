##############################################################################
#
# spooltd32.gp -- the Print Spool Transport Driver (spooltd.drvr) in C
# (Port32/ABI.md 13he): the parameters of spooltd.gp for gpgeode.  The 16-bit
# build keeps spooltd.gp.
#
##############################################################################
name spooltd.drvr

type driver, single

library geos
library ui
library ansic
library spool
library mailbox

longname "Print Spool Transport"
tokenchars "MBTD"
tokenid 0
