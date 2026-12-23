##############################################################################
#
# Parameters file for: slides.geo (Port32: slides.gp without the 16-bit
# resources of the asm build; Port32/ABI.md 13fh)
#
##############################################################################
name slides.app
longname "Slide Show"

tokenchars "Slid"
tokenid 0

type	appl, process

class	ScrapBookClass
appobj	ScrapBookApp

heapspace 11665

library	geos
library	ui
library	text
library	impex
library	ansic
library	convert noload
library	saver
library	color

resource AppSCMonikerResource lmem read-only shared
resource DatafileMonikerListResource lmem read-only shared

resource AppInterface ui-object
resource PrimaryInterface ui-object
resource MenuInterface ui-object
resource ScrapNameListInterface ui-object
resource UIDocCtrlInterface ui-object
resource ScrapRunByAppUI object
resource ScrapViewAreaUI ui-object
resource ScrapStrings lmem shared read-only
resource UserLevelUI ui-object

export ScrapbookApplicationClass
export ScrapBookListClass
export SlideShowClass
