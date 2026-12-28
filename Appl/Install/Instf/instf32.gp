##############################################################################
# instf32.gp -- Universal Installer (install.app) in C (Port32): instf.gp's
# parameters for gpgeode.  Instf is goc only (no asm); the 16-bit parameters stay
# in instf.gp.
##############################################################################
name install.app
longname "Universal Installer"
usernotes "English FreeGEOS Version 6.0.1"
type appl, process, single
class IFProcessClass
export IconEditDialogClass
export FileSelectDialogClass
export IFDocumentControlClass
appobj IFApp
tokenchars "IstF"
tokenid    16480
library geos
library ui
library ansic
resource AppResource ui-object
resource Interface ui-object
resource DocumentUI object
resource DialogResource ui-object
resource IconEditResource ui-object
resource DebugResource ui-object
resource MonikerResource lmem read-only shared
resource IconEditDataResource lmem read-only shared
