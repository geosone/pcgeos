#
# The impex library (impex.lib) in C, beside the asm (impex.gp for the
# 16-bit build).  The entries keep the numbers of impex.gp: the classes,
# the routines for translation libraries and applications, then their C
# names (IMPEXCREATETEMPFILE ...): the asm's C stubs (mainC.asm, uiC.asm)
# are the same C routines here, exported a second time.  The objects and
# strings come from UI/uiMain.ui, Map/mapCtrl.ui and Main/mainStrings.ui
# (uic -g).
#
name impex.lib

library	geos
library	ui
# (Port32: strcpy, strncpy, strchr, strlen of the C port; GEOS's C
# library, ABI.md section 13bf)
library	ansic

type	library, single

entry	ImpexLibraryEntry

longname "Impex Library"
tokenchars	"IMPX"
tokenid		0

resource Strings		lmem, read-only, shared
resource ControllerStrings	lmem, read-only, shared
resource TransErrorStrings	lmem, read-only, shared
resource ImpexMapControlUI	ui-object, read-only, shared
resource ExportNotifyUI		ui-object, read-only, shared
resource ImportNotifyUI		ui-object, read-only, shared
resource ImportControlUI	ui-object, read-only, shared
resource ImportToolboxUI	ui-object, read-only, shared
resource ExportControlUI	ui-object, read-only, shared
resource ExportToolboxUI	ui-object, read-only, shared

export	ImpexThreadProcessClass
export	FormatListClass
export	ImportExportClass
export	ImportControlClass
export	ExportControlClass
export	ImpexMapControlClass

export	ImpexCreateTempFile
export	ImpexDeleteTempFile
export	ImpexImportFromMetafile
export	ImpexExportToMetafile
export	ImpexUpdateImportExportStatus
export	ImpexImportExportCompleted

export	ImpexCreateTempFile as IMPEXCREATETEMPFILE
export	ImpexDeleteTempFile as IMPEXDELETETEMPFILE
export	ImpexImportFromMetafile as IMPEXIMPORTFROMMETAFILE
export	ImpexExportToMetafile as IMPEXEXPORTTOMETAFILE
export	ImpexUpdateImportExportStatus as IMPEXUPDATEIMPORTEXPORTSTATUS
export	ImpexImportExportCompleted as IMPEXIMPORTEXPORTCOMPLETED

incminor
export	MaskTextClass

incminor ImpexOpCompleted
