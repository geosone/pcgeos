#
# The bitmap library (bitmap.lib) in C, beside the asm (bitmap.gp for the
# 16-bit build).  The entries keep the numbers of bitmap.gp: the classes,
# the four tool routines and DrawBitmapToGState, then their "publish"ed
# C names (here "export ... as": the C stubs of bitmapC.asm and the asm
# routines are one C routine each).  ToolCallBitmap passed the message's
# registers through: it has no C interface and is skipped (the tools
# send their messages to TI_bitmap themselves).  The controllers'
# objects, the tool monikers, the fatbits templates and the strings come
# from uiManager.ui (uic -g); PointerImages from pointerImages.goc.
#
name bitmap.lib

library	geos
library	ui

type	library, single

longname "Bitmap Library"
tokenchars	"BMAP"
tokenid		0

entry BitmapEntry

resource BitmapTCMonikerResource		lmem, read-only, shared
resource BitmapTMMonikerResource		lmem, read-only, shared
resource BitmapTCGAMonikerResource		lmem, read-only, shared
resource VisBitmapToolControlToolboxUI		ui-object, read-only, shared
resource VisBitmapControlUIStrings		lmem, read-only, shared
resource VisBitmapFormatControlUI		ui-object, read-only, shared
resource FatbitsInteractionAndViewTemplate	ui-object, read-only, shared
resource FatbitsAndContentTemplate		object, read-only, shared
resource BitmapUndoStrings			lmem, read-only, shared
resource PointerImages				lmem, read-only, shared

export VisBitmapClass
export BitmapBackupProcessClass
export ToolClass
export DragToolClass
export LineToolClass
export RectToolClass
export DrawRectToolClass
export EllipseToolClass
export DrawEllipseToolClass
export PencilToolClass
export EraserToolClass
export FloodFillToolClass
export SelectionToolClass
export VisFatbitsClass
export FatbitsToolClass

export VisBitmapToolControlClass
export VisBitmapToolItemClass
export VisBitmapFormatControlClass

export ToolGrabMouse
export ToolSendAllPtrEvents
export ToolReleaseMouse
# ToolCallBitmap (registers only)
skip 1

export DrawBitmapToGState

incminor

export ToolGrabMouse as TOOLGRABMOUSE
export ToolSendAllPtrEvents as TOOLSENDALLPTREVENTS
export ToolReleaseMouse as TOOLRELEASEMOUSE
export DrawBitmapToGState as DRAWBITMAPTOGSTATE

incminor BitmapFormatPicker
