##############################################################################
#
# wclock32.gp -- wclock.gp for Port32: World Clock in C (wcMain.goc,
# wcInit.goc, wcInitFile.goc, wcLists.goc, wcUI.goc, after the asm of the
# same names), the UI from wc.ui (uic -g).  The 16-bit build keeps
# wclock.gp.  The exports after the classes are the test driver's: the
# saved state, the time zone of a place, the date arithmetic, the
# formatted time of a city.  Port32/ABI.md 13fg.
#
##############################################################################
name wclock.app
type appl, process, single

class	WorldClockProcessClass
appobj 	WorldClockApp

longname	"World Clock"
tokenchars	"WCLK"
tokenid		0

stack	2000

library geos
library ui
library ansic

export	WorldClockApplicationClass
export	CustomApplyInteractionClass
export	GenFastInteractionClass
export	GenNotSmallerThanWorldMapInteractionClass
export	OptionsInteractionClass
export	SpecialSizePrimaryClass

export	wcSaved
export	WorldClockResolvePointToTimeZone
export	NormalizeTimeDate
export	DaysInMonth
export	WorldClockFormatTimeDate
export	WorldClockReadDataFileFrom
export	WorldClockInitCityDatabase
export	WorldClockFormCityNameText
export	WorldClockMapCityToCountryAndCity
export	WorldClockMapCountryAndCityToCity
export	IsPointInTimeZone
export	cityInfo
export	cityNamesIndex
export	countryCityNamesIndex
export	countryNamesIndex
export	timeZoneInfo
export	worldMapBitmap
export	cityCount
export	countryCount
export	cityInfoSize
export	dataFileLoaded
export	wcData
