##############################################################################
#
# wmatsrv.gp -- the server of the IACP launch of Crossword with the token
# "WMat" (iacpsrv.goc).
#
##############################################################################
name     wmatsrv.app
longname "IACP Server WMat"
tokenchars "WMat"
tokenid    16431
type   appl, process, single
class  IASProcessClass
appobj IASApp
library geos
library ui
resource IASAppObjects object
