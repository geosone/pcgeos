##############################################################################
#
# kerrtest.gp -- the driver of the app.kerr tests (Port32/Tests): a
# process that sends the Kernel Error Tester (Appl/Test/KernelErrorTest,
# started by the UI through "[ui] execOnStartup") the messages of its
# triggers, from its own thread.
#
##############################################################################
name     kerrtest.app
longname "Kerr Test Driver"
tokenchars "KETD"
tokenid    0

type   process, single
class  KTProcessClass

library geos
library ui
library ansic

export ktState
export KTStep
