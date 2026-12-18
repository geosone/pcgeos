##############################################################################
#
# glbisrv.gp -- the server of the IACP launch of Crossword with the token
# "GlbI" (iacpsrv.goc).
#
##############################################################################
name     glbisrv.app
longname "IACP Server GlbI"
tokenchars "GlbI"
tokenid    16431
type   appl, process, single
class  IASProcessClass
appobj IASApp
library geos
library ui
resource IASAppObjects object
