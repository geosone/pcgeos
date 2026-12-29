##############################################################################
#
# GeoExplorer (GeoSafari, safari2.app) for the 32-bit build, from
# safari2.gp: the application is C (goc) already.  safari2.gp stays for the
# 16-bit build.
#
##############################################################################
name safari2.app
longname "GeoExplorer"
type	appl, process, single
class	SafariProcessClass
appobj	SafariAppObj
tokenchars "GEPL"
tokenid 0
library	geos
library	ui
library safari
library ansic
library game
library sound
library wav

resource APPRESOURCE ui-object
resource APPICONS data object
resource INTERFACE ui-object
resource OPTIONSUI ui-object
resource STRINGS   lmem shared read-only
resource BACKBITMAPS1   lmem shared read-only
resource BACKBITMAPS2   lmem shared read-only
resource UIBITMAPS lmem shared read-only

export SafGameCardClass
export LogoDisplayClass
export GameTimerClass
export PlayerInputClass
export SafariAppClass
export SafBackgroundClass
