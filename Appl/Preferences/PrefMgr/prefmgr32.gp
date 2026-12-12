##############################################################################
#
# prefmgr32.gp -- the Preferences manager in C (Port32), beside the asm
# (prefmgr.gp for the 16-bit build).  The build is prefmgr.gp's with
# PREFMGR, without GPC_VERSION and GPC_ONLY.  The UI, the strings and the
# monikers come from prefmgr.ui (uic -g); the moniker resources are LMem
# blocks.  The libraries the asm took through UseLib (text, spool, spell,
# config) are named here; ansic for the C library's routines.  The serial
# driver the asm imported is loaded when the modem's media are set
# (prefmgrModem.goc).  Port32/ABI.md 13ck.
#
##############################################################################
name prefmgr.app
longname "Preferences"
tokenchars "PMGR"
tokenid 0
type	appl, process, single
class	PrefMgrClass
appobj	PrefMgrApp

# (as prefmgr.gp)
heapspace 15676
stack 3000

library	geos
library	ui
library spool
library text
library spell
library config
library	ansic

resource AppResource		object
resource MainUI			object
resource PrinterUI		object
resource ModemUI		object
resource SerialUI		object
resource TextUI			object
resource AppLCMonikerResource	lmem read-only shared
resource AppLMMonikerResource	lmem read-only shared
resource AppLCGAMonikerResource	lmem read-only shared
resource AppHCMonikerResource	lmem read-only shared
resource AppSCMonikerResource	lmem read-only shared
resource AppSMMonikerResource	lmem read-only shared
resource AppSCGAMonikerResource	lmem read-only shared
resource AppTCMonikerResource	lmem read-only shared
resource AppTMMonikerResource	lmem read-only shared
resource AppTCGAMonikerResource	lmem read-only shared
resource Strings		lmem read-only shared
resource PrefMgrStrings		lmem read-only shared

export PrefNotifyDialogClass
export PrefTitledTriggerClass
export PrefMgrApplicationClass
export VisOpenModem
export VisOpenText
export TextCloseEditBox
export VisOpenChooseDictionary
export VisOpenPrinter
export PrefSerialDialogClass
