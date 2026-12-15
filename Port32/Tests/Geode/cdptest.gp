##############################################################################
#
# cdptest.gp -- the driver of the app.cdplayer test (Port32/Tests): a
# process that does to the CD Player (Appl/Calendar/CDPlayer, started by
# the UI through "[ui] execOnStartup") what the user does, from its own
# thread, and reads its displays back.
#
##############################################################################
name     cdptest.app
longname "CD Player Test Driver"
tokenchars "CDPD"
tokenid    0
type   process, single
class  CDTProcessClass
library geos
library ui
export cdtState
export CDTStep
