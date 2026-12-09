##############################################################################
#
# manager32.gp -- the parameters of GeoManager in C (Port32,
# CMakeLists.txt); the 16-bit build keeps manager.gp.  As manager.gp with
# FILEMGR (the token "DESK") and not DO_PIZZA; the code resources of the
# asm (FixedCode, InitCode, FileMgrsClassStructures) are C's own.
# ansic for the C library's routines.  Port32/ABI.md 13bw.
#
##############################################################################
name manager.app
longname "GeoManager"
tokenchars "DESK"
tokenid 0

type	appl, process, single

class	DesktopClass
appobj	Desktop

library	geos
library	ui
library shell
library ansic

resource DragIconResource 		data read-only
resource GenAppInterface		ui-object
resource Interface 			ui-object
resource PrimaryInterface 		ui-object
resource TreeUI 			ui-object
resource FileOperationUI 		ui-object
resource MenuMoveUI 			ui-object
resource MenuRecoverUI 			ui-object
resource MenuCopyUI			ui-object
resource MiscUI 			ui-object
resource ActiveUI 			ui-object
resource ProgressUI 			ui-object
resource ToolUI 			ui-object
resource DiskMenuResource 		ui-object
resource IconAreaResource 		ui-object
resource IconAreaTemplates 		ui-object read-only
resource DesktopUI 			object
resource FolderWindowTemplate 		ui-object read-only
resource FolderObjectTemplate 		object read-only
resource MonikerResource 		shared lmem read-only
resource AppLCMonikerResource 		shared lmem read-only
resource AppLMMonikerResource 		shared lmem read-only
resource AppSCMonikerResource 		shared lmem read-only
resource AppSMMonikerResource 		shared lmem read-only
resource AppSCGAMonikerResource 	shared lmem read-only
resource AppYMMonikerResource 		shared lmem read-only
resource AppYCMonikerResource 		shared lmem read-only
resource AppDrivesSCMonikerResource 	shared lmem read-only
resource AppDrivesSMMonikerResource 	shared lmem read-only
resource AppDrivesSCGAMonikerResource 	shared lmem read-only
resource AppDrivesYMMonikerResource 	shared lmem read-only
resource AppIconAreaSCMonikerResource 	shared lmem read-only
resource AppIconAreaSMMonikerResource 	shared lmem read-only
resource AppIconAreaSCGAMonikerResource shared lmem read-only
resource DeskStringsCommon 		lmem shared read-only
resource DeskStringsRare 		lmem shared read-only
resource DeskTriggerMonikers 		lmem shared read-only
resource DOSLauncherResource 		ui-object
resource DummyResource 			object

export DesktopViewClass
export DeskVisClass
export ShellObjectClass
export TreeClass
export FolderClass
export DeskApplicationClass
export DeskDisplayGroupClass
export DeskDisplayClass
export DeskToolClass
export DirToolClass
export DriveToolClass
export DriveLetterClass
export DriveListClass
export FileOperationBoxClass
export FileOpAppActiveBoxClass
export FileOpFileListClass
export CancelTriggerClass
export PathnameStorageClass
export WFileSelectorClass
export ToolAreaClass
export ToolManagerClass
export ToolTriggerClass
export DeskDisplayControlClass
export MaximizedPrimaryClass
