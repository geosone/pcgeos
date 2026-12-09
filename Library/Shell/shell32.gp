#
# shell32.gp -- the parameters of the shell library in C (Port32,
# CMakeLists.txt); the 16-bit build keeps shell.gp.  The same exports in
# the same order; SHELLREPORTFILEERROR, the C stub, is
# ShellReportFileError itself.
#
name shell.lib
longname 	"Shell Library"
tokenchars	"SHLL"
tokenid		0
type	library, single
library	geos
library ui
library ansic

resource ShellFileErrorStrings	lmem read-only shared

export	ShellSetObjectType
export	ShellGetObjectType
export	ShellSetToken
export	ShellGetToken
export  ShellAllocPathBuffer
export  ShellAlloc2PathBuffers
export	ShellFreePathBuffer
export  ShellSetFileHeaderFlags
export	ShellPushToRoot
export	ShellBuildFullFilename
export	ShellCombineFileAndPath
export	FileComparePathsEvalLinks
export	ShellLoadMoniker
export	ShellDefineTokens
export	ShellCreateDirInfo
export	ShellOpenDirInfo
export	ShellCloseDirInfo
export	ShellSearchDirInfo
export	ShellSetPosition
export	ShellGetPosition
export	ECCheckDirInfo
export	ShellOpenDirInfoRW
export	ShellReportFileError
export	ShellReportError
export	ShellGetTrueDiskHandleFromFQT
export	ShellGetRemoteFlagFromFQT
export	IconListClass
export	IconDisplayClass
export	ShellGetFileHeaderFlags
export	ShellDropFinalComponent
export	ShellBufferOpen
export	ShellBufferClose
export	ShellBufferReadLine
export	ShellBufferReadNLines
export	ShellBufferLock
export	ShellBufferUnlock
