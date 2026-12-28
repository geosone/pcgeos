##############################################################################
# instc32.gp -- Install Creator (ICreat.app) in C (Port32): instc.gp's parameters
# for gpgeode.  Instc is goc only (no asm); the 16-bit parameters stay in instc.gp.
##############################################################################
name ICreat.app
longname "Install Creator"
usernotes "English FreeGEOS Version 6.1.0"
type appl, process, single
class ICProcessClass
export ICOptionsDialogClass
export FileSelectDialogClass
export IconEditDialogClass
export InifEditDialogClass
export SelectDirOrFileDialogClass
export	SmartTextClass
export ICApplicationClass
appobj ICApp
platform geos20
tokenchars "ICre"
tokenid    16480
library geos
library ui
library ansic
library math
resource AppResource ui-object
resource Interface ui-object
resource DocumentUI object
resource DialogResource ui-object
resource MonikerResource lmem read-only shared
resource DataResource lmem read-only shared
resource IconEditResource ui-object
resource InifUIResource lmem read-only shared
resource InifDialogResource ui-object
resource FToolDataResource lmem read-only shared
resource FToolDialogResource ui-object
