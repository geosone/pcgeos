# meta32.gp -- meta.gp for the 32-bit build: the exports by the C names of
# the functions (the 16-bit build exports the Pascal upper case names).
##############################################################################
#
# PROJECT:      Meta
# FILE:         Meta.gp
#
# AUTHOR:       Marcus Groeber
#
##############################################################################

name            meta.lib
longname        "Meta Drawing Layer"
tokenchars      "META"
tokenid         16424

type            library, single

library	geos
library	ui
library ansic
library grobj
library math

export rad
export phi
export Meta_SetLineColor
export Meta_SetAreaColor
export Meta_SetFillRule
export Meta_SetLineStyle
export Meta_SetLineWidth
export Meta_SetAreaFill
export Meta_SetLineFill
export Meta_SetScaling
export Meta_GetScaling
export Meta_SetClipRect
export Meta_SetPatternBack
export Meta_SetTransparency
export Meta_Line
export Meta_Polyline
export Meta_Polygon
export Meta_Rect
export Meta_Ellipse
export Meta_EllipticalArc
export Meta_ArcThreePoint
export Meta_BeginPath
export Meta_EndPath
export Meta_TextAt
export Meta_Start
export Meta_End

export ReadHPGL
export ReadCGM
