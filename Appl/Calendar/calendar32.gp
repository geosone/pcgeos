##############################################################################
#
# calendar32.gp -- Calendar (geoplanner.app) in C (Port32): geoplan.gp's
# build of local.mk (NO_PEN_SUPPORT: no ink; no DO_PIZZA holidays, no
# GPC, no mailbox).  The code resources of the asm are the C code; the
# resources here are the data: the UI (UI/uiManager.ui through uic -g),
# the monikers and the strings.  The 16-bit build keeps geoplan.gp.
#
##############################################################################
name geoplanner.app
longname "Calendar"
tokenchars "PLNR"
tokenid 0
type	appl, process
stack	2000
class	GeoPlannerClass
appobj	Calendar

library	geos
library	ui
library text
library spool
library config
library ansic

resource AppResource		ui-object
resource PrimaryInterface	ui-object
resource Interface		ui-object
resource MenuBlock		ui-object
resource PrintBlock		ui-object
resource PrefBlock		ui-object
resource SetAlarmBlock		ui-object
resource RepeatBlock		ui-object
resource OptionsBlock		ui-object
resource DocumentBlock		object
resource DPResource		object
resource AlarmTemplate		ui-object read-only
resource AppSCMonikerResource	lmem read-only shared
resource AppTCMonikerResource	lmem read-only shared
resource DataBlock		lmem read-only shared
resource ErrorBlock		lmem read-only shared

export YearClass
export MonthClass
export DayPlanClass
export DayEventClass
export PrintEventClass
export MyTextClass
export CustomSpinClass
export DateArrowsClass
export MonthValueClass
export MyPrintClass
export MySearchClass
export SizeControlClass
export ReminderClass
export CalendarPrimaryClass
export CalendarAppClass
export CalendarSRCClass
export CalendarTimeDateControlClass
