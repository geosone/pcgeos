##############################################################################
#
# hotspot32.gp -- the HotSpot library (hotspot.lib) in C (Port32/ABI.md):
# the parameters of hotspot.gp for gpgeode.  The 16-bit build keeps
# hotspot.gp.
#
##############################################################################
##############################################################################
#
# hotspot32.gp -- the parameters of hotspot.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of hotspot.gp.  The 16-bit build keeps hotspot.gp.
#
##############################################################################
name    hotspot.lib

longname        "HotSpot Library"
tokenchars      "HOTS"
tokenid         0

type            library, single


library geos
library ui
library grobj
library spline
library text
library ansic

export	HotSpotHeadClass
export	HotSpotManagerClass
export	GenHotSpotClass
export	HotSpotRectClass
export	HotSpotSplineGuardianClass
export	HotSpotSplineWardClass
export	HotSpotPointerClass
export	HotSpotGroupClass
export	HotSpotTextClass

export	HotSpotTextUpdateHotSpotArray
