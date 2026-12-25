##############################################################################
#
# ntaker32.gp -- ntaker.gp for Port32: the Note Taker in C (the .goc files
# beside the asm of Document/, the UI from UI/uiMain.ui by uic -g).  The
# 16-bit build keeps ntaker.gp.  Port32/ABI.md 13fu.
#
##############################################################################
name ntaker.app
longname "Note Taker"
type	appl, process
class	NTakerProcessClass
appobj	NTakerApp
tokenchars "NTKR"
tokenid 0

library	geos
library	ui
library	pen
library text
library	spool
library	ansic

resource AppResource ui-object
resource Interface ui-object
resource DisplayUI ui-object
resource DialogUI ui-object
resource InkDialogUI ui-object
resource UserLevelUI ui-object
resource Strings lmem read-only shared
resource DocumentUI object
resource AppSCGAMonikerResource lmem read-only shared
resource AppLCGAMonikerResource lmem read-only shared
resource AppSMMonikerResource   lmem read-only shared
resource AppSCMonikerResource   lmem read-only shared
resource AppTCMonikerResource   lmem read-only shared
resource AppLMMonikerResource   lmem read-only shared
resource AppLCMonikerResource   lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared
resource AppTMMonikerResource   lmem read-only shared

export NTakerDocumentClass
export NTakerInkClass
export NTakerProcessClass
export NTakerTextClass
export NTakerDisplayClass
export NTakerApplicationClass
export TitledGenTriggerClass
