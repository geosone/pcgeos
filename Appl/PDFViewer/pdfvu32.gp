# pdfvu32.gp -- the parameters of the PDF Viewer for 32 bits (Port32/ABI.md
# 13hn).  The code resources of pdfvu.gp are the 16-bit code segments: with
# 32 bits there are none, so only the object and data resources remain.
name pdfvu.app
longname "PDF Viewer"
type	appl, process, single
class	PDFProcessClass
appobj	PDFApp
tokenchars "PDFV"
tokenid 0
heapspace 70k
stack 5000
library	geos
library ui
library ansic
library spool
library zlib
library ijgjpeg
resource OPTABLE lmem read-only shared
resource FAXCODES lmem read-only shared
resource ENCODINGS lmem read-only shared
resource ENCODINGNAMES lmem read-only shared
resource WIDTHS lmem
resource CRYPTDATA lmem read-only shared
resource AppSCIconResource lmem read-only shared
resource AppTCIconResource lmem read-only shared
resource AppResource ui-object
resource Interface ui-object
resource DocumentUI object
resource DisplayUI object shared read-only
resource StringResource lmem
export PDFDocumentClass
export PDFDocumentControlClass
export PDFImageInteractionClass
export PDFPageControlClass
export PDFPasswordTextClass
