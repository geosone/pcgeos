# localize32.gp -- ResEdit (resedit.app, the Localize directory) in C
# (Port32), beside the asm (localize.gp for the 16-bit build).  The UI
# is UI/uiManager.ui (uic -g).  Port32/ABI.md 13et.
name resedit.app
longname "ResEdit"
type	appl, process
stack	3000
class	ResEditProcessClass
appobj	ResEditApp
tokenchars "RSED"
tokenid 0

library	geos
library	ui
library	text
library	spool
library	ansic
library	bitmap

# Icons
resource AppLCMonikerResource ui-object read-only discardable
resource AppSCMonikerResource ui-object read-only discardable
resource AppLMMonikerResource ui-object read-only discardable
resource AppSMMonikerResource ui-object read-only discardable
resource AppLCGAMonikerResource ui-object read-only discardable
resource AppSCGAMonikerResource ui-object read-only discardable

# General UI -- UI thread
resource AppResource 	 ui-object
resource PrimaryUI 	 ui-object
resource FileMenuUI 	 ui-object
resource ProjectMenuUI 	 ui-object
resource DisplayTemplate ui-object read-only shared
resource PrintUI 	 ui-object

# General data -- application thread
resource AppDocUI 	 object
resource ContentTemplate object read-only shared
resource MiscObjectUI 	 object
resource StringsUI	 lmem read-only shared
resource ErrorStrings	 lmem read-only shared
resource DummyResource	 lmem discardable data
resource BitmapTemplate	 object read-only shared
resource ResEditKeywordResource  lmem read-only shared
resource ImportResource  lmem
resource BatchStringsUI  lmem read-only shared

export  ResEditApplicationClass
export  ResEditContentClass
export	ResEditGlyphClass
export  ResEditDocumentClass
export  ResEditTextClass
export  ResEditValueClass
export  ResEditMnemonicTextClass
export  ResEditDisplayClass
export	ResEditGenDocumentControlClass
export	ResEditFileSelectorClass
export	ResEditImpTextClass
export	ResEditViewClass
