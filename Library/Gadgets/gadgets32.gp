##############################################################################
#
# gadgets32.gp -- the Interface Gadgets library (gadgets.lib) in C
# (Port32/ABI.md): the parameters of gadgets.gp for gpgeode.  The 16-bit
# build keeps gadgets.gp.  Ported file by file (one C file per asm file,
# Library/Gadgets/CMakeLists.txt says which); the exports are those of the
# classes ported so far.
#
##############################################################################
name gadgets.lib

library geos
library ui
library ansic

type	library, single

longname	"Interface Gadgets"
tokenchars	"EXGD"
tokenid		0

resource GadgetsStrings			lmem read-only shared
resource ControlStrings			lmem
resource TimeInputUI			ui-object read-only shared
resource DateInputUI			ui-object read-only shared
resource DateSelectorUI		ui-object read-only shared
resource TimerUI			ui-object read-only shared

export RepeatTriggerClass
export TimeInputClass
export DateInputClass
export DateSelectorClass
export TimerClass
export BatteryIndicatorClass

# the shared routines of uiCommon.goc that the test (gadgtest) calls; the
# asm ones are "global" within the geode only
export IncrementTime
export DecrementTime
export IncrementOffsetTime
export DecrementOffsetTime
export IncrementDate
export DecrementDate
export IncrementWeek
export DecrementWeek
export IncrementMonth
export DecrementMonth
export IncrementYear
export DecrementYear
export GetWeekNumber
export StrCopy
export StrCat
export GetSystemTimeSeparator
export GetSystemDateSeparator
export GetSystemDateSeparator
export TimeInputParseString
export TimeInputTextClass
export DateInputTextClass
export KeyToMsg
export KeyFuncStick
