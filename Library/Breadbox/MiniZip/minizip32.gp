##############################################################################
#
# minizip32.gp -- the ZIP file library (minizip.lib, Breadbox) in C
# (Port32/ABI.md): the parameters of minizip.gp for gpgeode.  The 16-bit
# build keeps minizip.gp, whose entries are the Pascal names (UNZINITUNZDESC
# ...); here they have the C names, in the order of minizip.gp.
#
##############################################################################
name minizip.lib
longname "zlib ZIP file support"
tokenchars "mzip"
tokenid 16480
type	library, single

library	geos
library	ansic
library	ui
library	zlib

export	UnzInitUnzDesc
export	UnzDestroyUnzDesc
export	UnzGetGlobalInfo
export	UnzGetCurrentFileInfo
export	UnzGoToFirstFile
export	UnzGoToNextFile
export	UnzOpenCurrentFile
export	UnzReadCurrentFile
export	UnzTell
export	UnzEof
export	UnzCloseCurrentFile
export	UnzGetGlobalComment
export	unzStringFileNameCompare
export	UnzLocateFile
export	UnzGetLocalExtrafield
export	UnzGetGoToAtInfo
export	UnzGoToFileAt
export	ZipCreateNewZipDesc
export	ZipOpenNewFileInZip
export	ZipWriteInFileInZip
export	ZipCloseFileInZip
export	ZipCloseArchive
export	ZipOpenFileForZip
export	ZipGetFullDosPath
export	ZipWriteFileToZip
export	ZipWritePathToZip
export	ZipGetZipFileInfo
export	ZipFdatToDosDate
export	UnzDosDateToFdat
export	UnzSetNewFileHandle
export	ZipCancelCloseFileInZip
