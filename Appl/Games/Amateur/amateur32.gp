##############################################################################
#
# Amateur Night (amateur.app) for the 32-bit build, from amateur.gp: the
# game is C (the .goc files beside the asm).  amateur.gp stays for the
# 16-bit build.
#
##############################################################################
name amateur.app
longname "Amateur Night"
tokenchars "AMAT"
tokenid 0
type	appl, process, single
class	AmateurProcessClass
appobj	ScudApp
library	geos
library	ui
library text
library sound
library game
library ansic

resource Interface ui-object
resource GameObjects object
resource StringsUI lmem
resource CursorResource data shared

resource AppSMMonikerResource lmem read-only shared
resource AppLMMonikerResource lmem read-only shared
resource AppSCMonikerResource lmem read-only shared
resource AppLCMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared
resource AppTCMonikerResource lmem read-only shared

resource ClownLCResource	lmem read-only shared
resource ClownLMResource	lmem read-only shared
resource ClownCGAResource	lmem read-only shared

resource BlasterLCResource	lmem read-only shared
resource BlasterLMResource	lmem read-only shared
resource BlasterCGAResource	lmem read-only shared

export AmateurProcessClass
export AmateurContentClass
export ClownClass
export MovableObjectClass
export AmateurPelletClass
export AmateurPeanutClass
export TomatoClass
export AmateurCloudClass
export BitmapClass
export BlasterClass
