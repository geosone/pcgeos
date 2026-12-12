##############################################################################
#
# perf32.gp -- the Performance Meter (Port32), beside perf.gp for the
# 16-bit build: the libraries the asm took (geos, ui, color; not the
# swap library: its structures are in perfInt.goh), and ansic for the
# C.  The code resources are the C files'.  Port32/ABI.md 13ch.
#
##############################################################################
name perf.app
longname "Perf"
type	appl, process
class	PerfProcessClass
appobj	PerfApp
tokenchars "PERF"
tokenid 0

library	geos
library	ui
library color
library ansic

resource PerfProcStrings	lmem data read-only shared
resource PerfUIStrings		lmem read-only shared	# (a data block: strings.ui)
resource AppResource		ui-object
resource Interface		ui-object
resource SettingsResource	ui-object
resource AppSCMonikerResource	read-only shared lmem
resource AppSMMonikerResource	read-only shared lmem
resource AppLCMonikerResource	read-only shared lmem
resource AppLMMonikerResource	read-only shared lmem
resource AppLCGAMonikerResource	read-only shared lmem
resource AppSCGAMonikerResource	read-only shared lmem

# (Port32: for the driver of the app.perf test, which reads the values
# the meters keep: Port32/Tests/Geode/pftest.goc)
export perfState
export numericLast
export statArray
export curNumGraphs
export timerHandle
