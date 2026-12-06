#
# The spline library (spline.lib) in C, beside the asm (spline.gp for the
# 16-bit build).  The entries keep the numbers of spline.gp: the classes,
# Blend and its "publish"ed C name (a plain export here, both the one C
# routine).  The controllers' objects, monikers and strings come from
# UI/uiMain.ui (uic -g); Strings from Spline/splineManager.goc.
#
name spline.lib

library	geos
library	ui

type	library, single

longname "Spline library"
tokenchars	"SPLN"
tokenid		0

resource MarkerGStringUI		lmem, read-only, shared
resource StringsUI			lmem, read-only, shared
resource Strings			lmem
resource MarkerControlUI		ui-object
resource PointUI			ui-object, read-only, shared
resource PointToolUI			ui-object, read-only, shared
resource PolylineUI			ui-object, read-only, shared
resource PolylineToolUI			ui-object, read-only, shared
resource SmoothnessUI			ui-object, read-only, shared
resource SmoothnessToolUI		ui-object, read-only, shared
resource OpenCloseUI			object
resource OpenCloseToolUI		object

export VisSplineClass
export SplineMarkerControlClass
export SplinePointControlClass
export SplinePolylineControlClass
export SplineSmoothnessControlClass
export SplineOpenCloseControlClass

export	Blend
incminor
export	Blend as BLEND
