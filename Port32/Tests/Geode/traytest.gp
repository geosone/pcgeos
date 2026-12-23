##############################################################################
#
# traytest.gp -- the driver of the app.trayapps test (Port32/Tests): a
# process that looks at TrayApps (Appl/SysTray/TrayApps, started by the UI
# through "[ui] execOnStartup") and presses its trigger.
#
##############################################################################
name     traytest.app
longname "TrayApps Test Driver"
tokenchars "TRTD"
tokenid    0
type   process, single
class  TRProcessClass
library geos
library ui
library ansic
export trState
export TRStep
