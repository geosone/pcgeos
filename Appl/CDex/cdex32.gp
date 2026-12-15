##############################################################################
#
# cdex32.gp -- CAddress Book (cdex.app) in C (Port32): cdex.gp's parameters
# for gpgeode.  CDex is goc only (no asm, not in the 16-bit build's
# Makefile list); the 16-bit parameters stay in cdex.gp.
#
##############################################################################
name cdex.app
longname "CAddress Book"

tokenchars "SAMP"
tokenid 0
type	appl, process, single
class	RolodexProcessClass
appobj	RolodexApp
library	geos
library	ui
library ansic
library text
library spool
library impex
library	ssmeta
library convert noload

resource APPRESOURCE ui-object
resource INTERFACE ui-object
resource SEARCHRESOURCE ui-object
resource WINDOWRESOURCE ui-object
resource MENURESOURCE ui-object
resource ROLDOCUMENTBLOCK object
resource TEXTRESOURCE lmem read-only shared
resource TEXTOBJECTPRINTUI ui-object

resource BUTTONRESOURCE read-only shared lmem

resource APPLCMONIKERRESOURCE read-only shared lmem
resource APPSCMONIKERRESOURCE read-only shared lmem
resource APPTCMONIKERRESOURCE read-only shared lmem

resource COLORLETTERSRESOURCE read-only data shared
resource COLORMIDSECTRESOURCE read-only data shared
resource COLORBOTTOMRESOURCE read-only data shared


export	LettersCompClass
export	LettersClass
export	NotesDialogClass
export	RolodexApplicationClass
export	RolDocumentControlClass
