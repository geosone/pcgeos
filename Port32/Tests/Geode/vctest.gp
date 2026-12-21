##############################################################################
#
# vctest.gp -- the driver of the app.vconvert test (Port32/Tests/Appl/
# test_vconvert.c): a process with the steps of a user of V-Convert
# (Appl/Breadbox/VConvert, the application of "[ui] execOnStartup"): the
# format and the options chosen, a file picked in the file selector,
# "Convert" pressed, the result copied to the clipboard and counted element
# by element, and the same file converted directly on the meta layer for
# the reference.
#
##############################################################################
name     vctest.app
longname "V-Convert Test Driver"
tokenchars "VCTT"
tokenid    0
type   process, single
class  VCTProcessClass
library geos
library ui
library text
library ansic
library math
library meta
export vcState
export VCTStep
