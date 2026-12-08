#
# The graphic object library (grobj.lib) in C, beside the asm (grobj.gp
# for the 16-bit build).  The entries keep the numbers of grobj.gp: the
# classes, the routines, then their "publish"ed C names (here "export ...
# as": the C stubs of bodyC.asm and grobjC.asm and the asm routines are
# one C routine each, see grobjProto.goh and CInclude/grobj.goh).  The
# controllers' objects, the tool monikers, GrObjBitmapFormatDialogUI and
# GrObjControlUIStrings come from UI/uiManager.ui (uic -g); Strings and
# ErrorStrings from Main/strings.goc, GrObjStyleStrings from
# Attr/attrStyleStrings.goc, the default attribute arrays from
# Attr/attrArrays.goc, PointerImages from GrObj/grobjUtils.goc.  The
# moniker resources are LMem blocks (the asm declared them ui-object).
#
name grobj.lib

library	geos
library	ui
library	bitmap
library	spline
library	color
library	text
library	styles
library	ruler
library	impex noload

type	library, single

longname "Graphic Object Library"
tokenchars	"GOBJ"
tokenid		0

resource PointerImages				lmem read-only shared
resource GrObjAreaAttr				lmem
resource GrObjLineAttr				lmem
resource GrObjStyle				lmem
resource GrObjCharAttr				lmem
resource GrObjTVCharAttr			lmem
resource GrObjParaAttr				lmem
resource GrObjTypeElements			lmem
resource GrObjGraphicElements			lmem
resource GrObjNameElements			lmem
resource GrObjTextStyle				lmem
resource Strings				lmem read-only shared
resource ErrorStrings				lmem read-only shared
resource GrObjStyleStrings			lmem read-only shared
resource GrObjTCMonikerResource			lmem read-only shared
resource GrObjTMMonikerResource			lmem read-only shared
resource GrObjTCGAMonikerResource		lmem read-only shared
resource GrObjHideShowControlUI			ui-object read-only shared
resource GrObjControlUIStrings			lmem read-only shared
resource GrObjDraftModeControlUI		ui-object read-only shared
resource GrObjCustomDuplicateControlUI		ui-object read-only shared
resource GrObjCreateControlUI			ui-object read-only shared
resource GrObjCreateToolControlUI		ui-object read-only shared
resource GrObjCustomShapeControlUI		ui-object read-only shared
resource GrObjOtherColorMonikerResource		lmem read-only shared
resource GrObjOtherMonoMonikerResource		lmem read-only shared
resource GrObjGradientFillControlUI		ui-object read-only shared
resource GrObjInstructionControlUI		ui-object read-only shared
resource GrObjObscureAttrControlUI		ui-object read-only shared
resource GrObjArcControlUI			ui-object read-only shared
resource GrObjNudgeControlUI			ui-object read-only shared
resource GrObjGroupControlUI			ui-object read-only shared
resource GrObjGroupToolControlUI		ui-object read-only shared
resource GrObjDefaultAttributesControlUI	ui-object read-only shared
resource GrObjDefaultAttributesToolControlUI	ui-object read-only shared
resource GrObjDuplicateControlUI		ui-object read-only shared
resource GrObjDuplicateToolControlUI		ui-object read-only shared
resource GrObjPasteInsideControlUI		ui-object read-only shared
resource GrObjPasteInsideToolControlUI		ui-object read-only shared
resource GrObjConvertControlUI			ui-object read-only shared
resource GrObjConvertToolControlUI		ui-object read-only shared
resource GrObjLocksControlUI			ui-object read-only shared
resource GrObjAlignColorMonikerResource		lmem read-only shared
resource GrObjAlignMonoMonikerResource		lmem read-only shared
resource GrObjAlignDistributeControlUI		ui-object read-only shared
resource GrObjAlignToGridColorMonikerResource	lmem read-only shared
resource GrObjAlignToGridMonoMonikerResource	lmem read-only shared
resource GrObjAlignToGridControlUI		ui-object read-only shared
resource GrObjRotateControlUI			ui-object read-only shared
resource GrObjScaleControlUI			ui-object read-only shared
resource GrObjTransformControlUI		ui-object read-only shared
resource GrObjSkewControlUI			ui-object read-only shared
resource GrObjToolControlToolboxUI		ui-object read-only shared
resource GrObjHandleControlUI			ui-object read-only shared
resource GrObjAreaAttrControlUI			ui-object read-only shared
resource GrObjLineAttrControlUI			ui-object read-only shared
resource GrObjLineAttrControlToolboxUI		ui-object read-only shared
resource GrObjDepthControlUI			ui-object read-only shared
resource GrObjDepthToolControlUI		ui-object read-only shared
resource GrObjFlipControlUI			ui-object read-only shared
resource GrObjFlipToolControlUI			ui-object read-only shared
resource GrObjStyleSheetControlUI		ui-object read-only shared
resource GrObjBitmapFormatDialogUI		ui-object read-only shared

export GrObjBodyClass
export GrObjHeadClass

export GrObjClass

export PointerClass
export RotatePointerClass
export ZoomPointerClass
export GrObjAttributeManagerClass
export RectClass
export RoundedRectClass
export EllipseClass
export LineClass
export ArcClass
export GStringClass
export GroupClass
export GrObjVisGuardianClass

export GrObjBitmapClass
export BitmapGuardianClass

export GrObjSplineClass
export SplineGuardianClass

export GrObjTextClass
export TextGuardianClass
export MultTextGuardianClass
export EditTextGuardianClass

export GrObjStyleSheetControlClass

export GrObjToolControlClass
export GrObjBitmapToolControlClass
export GrObjToolItemClass
export GrObjArcControlClass
export GrObjNudgeControlClass
export GrObjMoveInsideControlClass
export GrObjGroupControlClass
export GrObjDefaultAttributesControlClass
export GrObjConvertControlClass
export GrObjLocksControlClass
export GrObjDepthControlClass
export GrObjFlipControlClass
export GrObjCreateControlClass
export GrObjAlignDistributeControlClass
export GrObjAlignToGridControlClass
export GrObjRotateControlClass
export GrObjScaleControlClass
export GrObjHideShowControlClass
export GrObjDraftModeControlClass
export GrObjCustomShapeControlClass
export GrObjCustomDuplicateControlClass
export GrObjGradientFillControlClass
export GrObjDuplicateControlClass
export GrObjPasteInsideControlClass
export GrObjObscureAttrControlClass
export GrObjInstructionControlClass
export GrObjTransformControlClass
export GrObjSkewControlClass
export GrObjHandleControlClass
export GrObjAreaAttrControlClass
export GrObjAreaColorSelectorClass
export GrObjBothColorSelectorClass
export GrObjBackgroundColorSelectorClass
export GrObjLineAttrControlClass
export GrObjLineColorSelectorClass
export GrObjStartingGradientColorSelectorClass
export GrObjEndingGradientColorSelectorClass

export GrObjBodyProcessAllGrObjsInDrawOrderCommon
export GrObjBodyProcessSelectedGrObjsCommon

export GrObjBodyProcessAllGrObjsInDrawOrderCommon as GROBJBODYPROCESSALLGROBJSINDRAWORDERCOMMON
export GrObjBodyProcessSelectedGrObjsCommon as GROBJBODYPROCESSSELECTEDGROBJSCOMMON

export GrObjGetCurrentHandleSize
export GrObjDrawOneHandle

export GrObjGetNormalOBJECTDimensions
export GrObjCalcCorners
export GrObjGetCurrentNudgeUnits

export GrObjGetSpriteOBJECTDimensions
export GrObjGetAbsSpriteOBJECTDimensions
export GrObjResizeSpriteRelativeToSprite

export GrObjGetSpriteOBJECTDimensions as GROBJGETSPRITEOBJECTDIMENSIONS
export GrObjGetNormalOBJECTDimensions as GROBJGETNORMALOBJECTDIMENSIONS
export GrObjCalcCorners as GROBJCALCCORNERS
export GrObjResizeSpriteRelativeToSprite as GROBJRESIZESPRITERELATIVETOSPRITE
export GrObjGetAbsSpriteOBJECTDimensions as GROBJGETABSSPRITEOBJECTDIMENSIONS
export GrObjGetBodyOD as GROBJGETBODYOD
export GrObjMessageToBody as GROBJMESSAGETOBODY

export GrObjDraw32BitRect
export GrObjGetGrObjFullLineAttrElement
export GrObjBodyParseGString
export GrObjMessageToBody
export SplineGuardianTransformSplinePoints
export GrObjApplyNormalTransform
export GrObjTestSupportedTransferFormats

incminor

export GrObjGetCurrentHandleSize as GROBJGETCURRENTHANDLESIZE
export GrObjDrawOneHandle as GROBJDRAWONEHANDLE
export GrObjGetCurrentNudgeUnits as GROBJGETCURRENTNUDGEUNITS
export GrObjDraw32BitRect as GROBJDRAW32BITRECT
export GrObjBodyParseGString as GROBJBODYPARSEGSTRING
export SplineGuardianTransformSplinePoints as SPLINEGUARDIANTRANSFORMSPLINEPOINTS
export GrObjApplyNormalTransform as GROBJAPPLYNORMALTRANSFORM
export GrObjTestSupportedTransferFormats as GROBJTESTSUPPORTEDTRANSFERFORMATS

incminor

export GrObjBodyProcessSelectedGrObjsCommonPassFlag as GROBJBODYPROCESSSELECTEDGROBJSCOMMONPASSFLAG

incminor GrObjNewFor2_1
