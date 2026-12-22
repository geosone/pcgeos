##############################################################################
#
# ukitest.gp -- the driver of the app.uki test (Port32/Tests/Appl/
# test_uki.c): a process of its own that plays Uki (Appl/Games/Uki) as
# the user does; see ukitest.goc.
#
##############################################################################
name     ukitest.app
longname "Uki Test Driver"
tokenchars "UKTD"
tokenid    0
type   process, single
class  UKTProcessClass
library geos
library ui
library ansic
export ukState
export UKTStep
