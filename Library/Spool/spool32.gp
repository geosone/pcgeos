##############################################################################
#
# spool32.gp -- the print spool library, Port32 (C) build.
#
# The C port of spool.gp so far: a library with a process (SpoolProcClass)
# that prints the jobs of its queues on threads of their own, the
# PageSizeControl (UI/uiPageSizeCtrl.goc), the print dialog
# (SpoolSummonsClass, SpoolChangeClass: UI/uiSpoolSummons*.goc) and the
# PrintControl (PrintControlClass, SizeVerifyDialogClass:
# UI/uiPrintControl*.goc), the application object (spoolAppObj,
# SpoolApplicationClass) and the printer control panel
# (Process/processControlPanel.goc) with the express menu's "Printer
# Status" trigger (SpoolEMOMClass); not yet the error boxes of the
# spooler (Process/processError.c).  The entry numbers are those of spool.gp; what
# is not ported yet is skipped and its entry is empty.  The C stubs of the
# asm (SPOOLGETPAPERSIZE ...) are the C routines under a second entry.
#
##############################################################################
name	spool.lib
longname "Print Spool Library"
tokenchars "SL00"
tokenid 0
type	appl, library, process, single
# (an application, as spool.gp: its threads reserve heap space,
# GeodeRequestSpace)
heapspace 6k
class	SpoolProcClass
entry	SpoolLibraryEntry
appobj	spoolAppObj
library	geos
library	ui
export	PrintControlClass
export	SpoolSummonsClass
export	SpoolChangeClass
export	SpoolApplicationClass
export	PageSizeControlClass
export	SpoolGetNumPaperSizes
export	SpoolGetPaperString
export	SpoolGetPaperSize
export	SpoolConvertPaperSize
export	SpoolGetPaperSizeOrder
export	SpoolSetPaperSizeOrder
export	SpoolCreatePaperSize
export	SpoolDeletePaperSize
export	SpoolGetNumPrinters
export	SpoolGetPrinterString
export	SpoolGetPrinterInfo
export	SpoolCreatePrinter
export	SpoolDeletePrinter
export	SpoolGetDefaultPrinter
export	SpoolSetDefaultPrinter
export	SpoolCreateSpoolFile
export	SpoolSetDocSize
export	SpoolAddJob
export	SpoolDelJob
export	SpoolInfo
export	SpoolHurryJob
export	SpoolDelayJob
export	SpoolModifyPriority
export	SpoolVerifyPrinterPort
export	SpoolMapToPrinterFont
export	SpoolUpdateTranslationTable
export	SpoolSetDocSize as SPOOLSETDOCSIZE
export	SpoolGetDefaultPageSizeInfo
export	SpoolSetDefaultPageSizeInfo
# the C stubs of the asm are the same C routines
export	SpoolGetDefaultPageSizeInfo as SPOOLGETDEFAULTPAGESIZEINFO
export	SpoolSetDefaultPageSizeInfo as SPOOLSETDEFAULTPAGESIZEINFO
export	SpoolGetNumPaperSizes as SPOOLGETNUMPAPERSIZES
export	SpoolGetPaperString as SPOOLGETPAPERSTRING
export	SpoolGetPaperSize as SPOOLGETPAPERSIZE
export	SpoolConvertPaperSize as SPOOLCONVERTPAPERSIZE
export	SpoolGetPaperSizeOrder as SPOOLGETPAPERSIZEORDER
export	SpoolSetPaperSizeOrder as SPOOLSETPAPERSIZEORDER
export	SpoolCreatePaperSize as SPOOLCREATEPAPERSIZE
export	SpoolDeletePaperSize as SPOOLDELETEPAPERSIZE
export	SpoolGetNumPrinters as SPOOLGETNUMPRINTERS
export	SpoolGetPrinterString as SPOOLGETPRINTERSTRING
export	SpoolCreatePrinter as SPOOLCREATEPRINTER
export	SpoolDeletePrinter as SPOOLDELETEPRINTER
export	SpoolSetDefaultPrinter as SPOOLSETDEFAULTPRINTER
export	SpoolCreateSpoolFile as SPOOLCREATESPOOLFILE
export	SpoolDelJob as SPOOLDELJOB
export	SpoolInfo as SPOOLINFO
export	SpoolHurryJob as SPOOLHURRYJOB
export	SpoolDelayJob as SPOOLDELAYJOB
export	SpoolModifyPriority as SPOOLMODIFYPRIORITY
export	SpoolVerifyPrinterPort as SPOOLVERIFYPRINTERPORT
# (incminor PostZoomerMessages)
export	SizeVerifyDialogClass
# (incminor, incminor SpoolNewPost21)
export	SpoolEMOMClass
