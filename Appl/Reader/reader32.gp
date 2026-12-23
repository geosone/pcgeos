# Book Reader (reader.app) for Port32: reader.gp without the
# full-screen product (PRODUCT_FULL_SCREEN is a 16-bit product of its own).
name reader.app
longname "Book Reader"
type	appl, process, single
class	ReaderProcessClass
appobj	ContentViewApp
tokenchars "cntv"
tokenid 0
heapspace  5000
library	geos
library	ui
library conview
nosort
resource AppResource ui-object
resource ContentViewInterface ui-object
resource AppSCMonikerResource lmem read-only shared
resource AppSMMonikerResource lmem read-only shared
resource AppYCMonikerResource lmem read-only shared
resource AppYMMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared
