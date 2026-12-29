##############################################################################
#
# GeoExplorer Builder (safbuild.app) for the 32-bit build, from
# safbuild.gp: the application is C (goc) already.  safbuild.gp stays for
# the 16-bit build.
#
##############################################################################
name safbuild.app
longname "GeoExplorer Builder"
type	appl, process, single
class	SafBuildProcessClass
appobj	SafBuildApp
heapspace 8000
stack 6000
tokenchars "GEBL"
tokenid 0
library	geos
library	ui
library safari
library ansic
library wav

resource AppResource ui-object
resource Interface ui-object
resource DocumentUI object
resource Strings lmem shared read-only
resource AppIcons data object

export SafBuildAppClass
export SafBuildDocumentClass
export SBDocumentControlClass
export QuizDialogClass
export QuestionDialogClass
export SBIndicatorClass
export SBGameCardClass
export SBFileChooseClass
