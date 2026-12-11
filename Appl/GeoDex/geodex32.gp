##############################################################################
#
# geodex32.gp -- GeoDex ("Contacts") in C (Port32): geodex.gp's build
# (EXPORT, SEND_CONTROL, IMPEX_MERGE; no GPC, PRODUCT_NDO1998,
# _FAX_SUPPORT).  The code resources of the asm are the C code; the
# resources here are the data: the UI (UI/uiMain.ui through uic -g), the
# monikers, the strings and the card's bitmaps (Misc/misc*Bitmap.goc,
# LMem blocks in C).  The 16-bit build keeps geodex.gp.
#
##############################################################################
name geodex.app
longname "Contacts"
tokenchars "ADBK"
tokenid 0
type	appl, process
class	GeoDexClass
appobj	RolodexApp
# (geodex.gp's "driver serial": the Dial module loads the serial driver
# itself when it dials, SerialLoadDriver)

library	geos
library	ui
library text
library spool
library impex
library	ssmeta
library convert noload
library ansic

resource AppResource ui-object
resource Interface ui-object
resource SearchResource ui-object
resource WindowResource ui-object
resource MenuResource ui-object
resource RolDocumentBlock object
resource TextResource lmem read-only shared
resource TextObjectPrintUI ui-object
resource UserLevelUI ui-object
resource ImpexDialogResource ui-object

resource BWUpMonikerResource lmem read-only shared
resource BWDownMonikerResource lmem read-only shared

resource AppLCMonikerResource lmem read-only shared
resource AppSCMonikerResource lmem read-only shared
resource AppSCMonikerResource2 lmem read-only shared
resource AppSMMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared
resource AppLMMonikerResource lmem read-only shared
resource AppYCMonikerResource lmem read-only shared
resource AppYMMonikerResource lmem read-only shared
resource AppTCMonikerResource lmem read-only shared
resource AppTMMonikerResource lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared

resource ColorLettersResource lmem read-only shared
resource ColorMidsectResource lmem read-only shared
resource ColorBottomResource lmem read-only shared
resource BWLettersResource lmem read-only shared
resource BWMidsectResource lmem read-only shared
resource BWBottomResource lmem read-only shared
resource CGABWMidsectResource lmem read-only shared

export	LettersCompClass
export	LettersClass
export	TitledGenTriggerClass
export	NotesDialogClass
export	RolodexApplicationClass
export  BlackBorderClass
export  RolDocumentControlClass
