##############################################################################
#
# ssheetobj.gp -- a process geode for the library.ssheet test
# (Port32/Tests): a spreadsheet object (SpreadsheetClass) with its rulers
# and the document's chart body in a VM file, as GeoCalc's document sets
# them up: data, formulas, recalculation, formats, names, rows and
# columns, the clipboard, fill, sort, search, notes, drawing, charts,
# saved and read again.
#
##############################################################################
name     ssheetobj.app
longname "Spreadsheet Test Process"
tokenchars "SSOT"
tokenid    0
type   process, single
class  SSOProcessClass
appobj SSOApp
library geos
library ui
library math
library cell
library parse
library ruler
library text
library grobj
library chart
library ssmeta
library ssheet
resource SSOObjects object
resource SSOSheetUI object read-only shared
resource SSOBodyGOAM object read-only shared
export ssoState
export SSOStep
export TBodyClass
