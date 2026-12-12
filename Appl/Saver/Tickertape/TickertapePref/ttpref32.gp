#
# ttpref32.gp -- the parameters of ttpref.geo in C (tickertapepref.goc);
# the 16-bit build keeps ttpref.gp
#
name tickpf.lib
longname "Ticker Tape Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource TickerTapeOptions	object
export TickertapePrefGetPrefUITree
export TickertapePrefGetModuleInfo
