##############################################################################
#
# term32.gp -- GeoComm (term.app) in C (Port32): term.gp's PC build (no
# TELNET, DOVE, RESPONDER).  The code resources of the asm are the C
# code; the resources here are the data: the UI (termui.ui through uic
# -g), the strings and the monikers.  The serial driver is loaded by the
# Serial module (GeodeUseDriver), as GeoDex's Dial module does.  The
# 16-bit build keeps term.gp.
#
##############################################################################
name term.app
longname "GeoComm"
tokenchars "TERM"
tokenid 0
type	appl, process
class	TermClass
appobj	MyApp

library	geos
library	ui
library text
library ansic

heapspace 15368

resource InterfaceAppl ui-object
resource PrimaryInterface ui-object
resource MenuInterface ui-object
resource Interface ui-object
resource ModemUI ui-object
resource LineStatUI ui-object
resource RecvXModemStatusUI ui-object
resource RecvAsciiStatusUI ui-object
resource SendStatusUI ui-object
resource ProtocolUI ui-object
resource TermTypeUI ui-object
resource TransferUI ui-object
resource CaptureUI ui-object
resource ScriptUI ui-object
resource TermUI object
resource Strings lmem shared read-only
resource AppLCMonikerResource lmem shared read-only
resource AppLMMonikerResource lmem shared read-only
resource AppSCMonikerResource lmem shared read-only
resource AppSMMonikerResource lmem shared read-only
resource AppYCMonikerResource lmem shared read-only
resource AppYMMonikerResource lmem shared read-only
resource AppSCGAMonikerResource lmem shared read-only

export	ScreenClass
export	TermApplicationClass
export	ProtocolInteractionClass
export	TermTimedDialogClass
