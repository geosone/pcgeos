#
# letterpref32.gp -- the parameters of letterpref.geo in C (letterpref.goc); the
# 16-bit build keeps letterpref.gp
#
name ltrpref.lib
longname "Typographers Nightmare Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
library saver
library text
nosort
resource LetterPrefUIResource	object
export LetterPrefGetPrefUITree
export LetterPrefGetModuleInfo
