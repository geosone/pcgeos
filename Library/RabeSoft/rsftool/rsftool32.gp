##############################################################################
#
# rsftool32.gp -- the parameters of rsftool.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of rsftool.gp.  The 16-bit build keeps rsftool.gp.
#
##############################################################################

name            rsftool.lib
longname        "RabeSoft File Tool Library"
tokenchars      "FlTl"
tokenid         16480
usernotes	"Made by RABE-Soft 04/2020-03/2026\rEnglisch Version 1.8.4.3"

type            library, single


library         geos
library         ansic
library 	ui



resource DialogBoxResource	ui-object read-only shared
resource InfoTextResource	lmem read-only shared
resource InfoText2Resource	lmem read-only shared

export	SelectDirOrFileDialogClass



export	FileToolRequestChangeDir
export	FileToolExtendedRequestSelectFile
export	FileToolRequestDisk

export	FileToolPrintDateAndSize
export	FileToolGetFileSelectorFullPath
export	FileToolGetFileSelectorDirectoryPath
export	FileToolSetCurrentPathFromFileSelector
export	FileToolGetTextOptr


export	FileToolCompareProtocol
export	FileToolCompareRelease
export	FileToolCompareFileDateAndTime

export	FileToolFileDateToTimeDate


export	FileToolDropBackslash
export	FileToolMakeParentPath
export	FileToolAddPathElement
export	FileToolParseNameFromPath_old


export	FileToolCreateSubdir
export	FileToolCreatePath
export	FileToolGetCurrentDirName


export	FileToolExistFileGD

export	FileToolEnumSubdir
export	FileToolExtendedEnumSubdir
export	FileToolEnumDirsAndFiles
export	FileToolSortFileEnumResult
export	FileToolAdjustLinkDirs


export	FileToolInsertBuffer
export	FileToolDeleteRange
export	FileToolReplaceBuffer

export	FileToolCopyFile_old
export	FileToolDeleteFile_old
export	FileToolRenameFile
export	FileToolModifyDosName

export	FileToolSetExtAttr
export	FileToolReadLine
export	FileToolTrimLine

incminor

export	FileToolCopyFile_old2
export	FileToolMoveFile_old

incminor

export	FTCreateFileBuffer
export	FTReadBufferedFile
export	FTGetFilePosAtBufferedPosition
export	FTBufferedFileSkip
export	FTDestroyFileBuffer

incminor

export	FileToolExtEnumSubdirWithSkip


incminor

export	FileToolRequestInputFileName
export	FileToolExtendedRequestInputFileName
export	FileToolFindLastDotChar
export	FileToolGetDOSExtension

incminor

export	FileToolRequestInputFolderName
export	FileToolRequestInputCommonName

incminor

export	FileToolParseNameFromPath

incminor

export	FileToolDeleteFile_old2
export	FileToolCopyFile
export	FileToolMoveFile

incminor

export	FileToolReadLine2
export	FileToolDeleteFile
export	FileToolDeleteFileEasy
export	FileToolCopyFileEasy
export	FileToolMoveFileEasy
export	FileToolRenameFileNoRetry
export	FileToolModifyDosNameNoRetry


