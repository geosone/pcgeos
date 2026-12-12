##############################################################################
#
# setup32.gp -- Graphical Setup in C (Port32), beside the asm (setup.gp
# for the 16-bit build).  The build is setup.gp's without GPC_VERSION.
# The UI, the strings and the monikers come from setup.ui (uic -g).  The
# libraries the asm took through UseLib (spool, config, text for its
# texts) are named here; ansic for the C library's routines.  The serial
# and parallel drivers the asm imported are loaded when the application
# opens (setupPorts.goc).  Port32/ABI.md 13cq.
#
##############################################################################
name setup.app
longname "Graphical Setup"
tokenchars "PREF"
tokenid 0
type	appl, process, single
class	SetupClass
appobj	SetupApp

library	geos
library	ui
library spool
library text
library config
library	ansic

resource Interface		object
resource ScreenTemplates	object read-only shared
resource Strings		lmem read-only shared
resource SysInfoUI		lmem read-only shared
resource ColorUIBitmaps1	lmem read-only shared
resource ColorUIBitmaps2	lmem read-only shared

export	SetupScreenClass
export	SetupColorBoxClass
export	SetupDeviceListClass
export 	SetupTextDisplayClass
export	SetupDrawCornerArrows
export	PrinterSpecialDevice
export	SetupSPUISampleClass
export  SetupUIListClass
