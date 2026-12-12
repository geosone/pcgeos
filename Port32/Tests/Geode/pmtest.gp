##############################################################################
#
# pmtest.gp -- the driver of the app.prefmgr test (Port32/Tests): a
# process that sends the Preferences manager's objects (Appl/Preferences
# /PrefMgr, started by the UI through "[ui] execOnStartup") and those of
# its modules what the user would, from its own thread.
#
##############################################################################
name     pmtest.app
longname "Preferences Test Driver"
tokenchars "PMTD"
tokenid    0
type   process, single
class  PMTProcessClass
library geos
library ui
library config
library ansic
export pmtState
export PMTStep
