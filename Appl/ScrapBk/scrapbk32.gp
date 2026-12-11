##############################################################################
#
# scrapbk32.gp -- the Scrapbook in C (Port32), beside the asm (scrapbk.gp
# for the 16-bit build).  The build is scrapbk.gp's without GPC and
# SLIDE_SHOW_FEATURE (as local.mk): no ScrapBookDocumentClass, no
# NoBackupUI, no slide show.  The UI, the strings and the monikers come
# from scrapbk.ui (uic -g); the moniker resources are LMem blocks.  The
# application's classes are exported as in scrapbk.gp (the state file
# names them).  ansic for the C library's routines.  Port32/ABI.md 13bz.
#
##############################################################################
name scrapbk.app
longname "Scrapbook"
tokenchars "Scrp"
tokenid 0

type	appl, process

class	ScrapBookClass
appobj	ScrapBookApp

# (as scrapbk.gp: 20K document, as the document is async update)
heapspace 11665

library	geos
library	ui
library	text
library	impex
library	ansic
library	convert noload

resource AppLCMonikerResource		lmem read-only shared
resource AppLMMonikerResource		lmem read-only shared
resource AppYCMonikerResource		lmem read-only shared
resource AppYMMonikerResource		lmem read-only shared
resource AppSCMonikerResource		lmem read-only shared
resource AppSMMonikerResource		lmem read-only shared
resource AppSCGAMonikerResource		lmem read-only shared
resource DatafileMonikerListResource	lmem read-only shared
resource MonikerResource		lmem read-only shared

resource AppInterface			ui-object
resource PrimaryInterface		ui-object
resource MenuInterface			ui-object
resource ScrapNameListInterface		ui-object
resource UIDocCtrlInterface		ui-object
resource ScrapRunByAppUI		object
resource ScrapViewAreaUI		ui-object
resource ScrapStrings			lmem shared read-only
resource UserLevelUI			ui-object

export ScrapbookApplicationClass
export ScrapBookListClass
