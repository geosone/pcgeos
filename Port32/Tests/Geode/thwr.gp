##############################################################################
#
# thwr.gp -- a handwriting recognition library for the library.ui.boot.hwr
# test (Port32/Tests): the entries of hwr.h in the order of HWRRoutine.
#
##############################################################################
name     thwr.lib
longname "Test HWR Library"
tokenchars "THWR"
tokenid    0
type   library, single
library geos
export THWRBeginInteraction
export THWREndInteraction
export THWRReset
export THWRDisableCharRange
export THWREnableCharRange
export THWRSetCharFilterCallback
export THWRSetStringFilterCallback
export THWRAddPoint
export THWRAddPoints
export THWRDoGestureRecognition
export THWRDoSingleCharRecognition
export THWRDoMultipleCharRecognition
export THWRGetHWRManufID
export THWRSetContext
export THWRSetLanguage
export THWRGetGestureBounds
export THWRResetMacro
export THWRGetCharBounds
