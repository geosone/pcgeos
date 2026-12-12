#
# piecespref32.gp -- the parameters of piecespr.geo in C (piecespref.goc); the
# 16-bit build keeps piecespref.gp
#
name piecespf.lib
longname "Pieces Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource PiecesOptions	object
export PiecesPrefGetPrefUITree
export PiecesPrefGetModuleInfo
