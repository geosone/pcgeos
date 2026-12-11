##############################################################################
#
# sbtest.gp -- the driver of the app.scrapbook test (Port32/Tests): a
# process that sends the Scrapbook's objects (Appl/ScrapBk, started by the
# UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     sbtest.app
longname "Scrapbook Test Driver"
tokenchars "SBTD"
tokenid    0
type   process, single
class  SBTProcessClass
library geos
library ui
library text
library ansic
export sbtState
export SBTStep
