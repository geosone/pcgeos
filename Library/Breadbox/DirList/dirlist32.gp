##############################################################################
#
# dirlist32.gp -- the parameters of dirlist.gp for gpgeode (Port32/ABI.md): the
# exports have their C names, in the order of dirlist.gp.  The 16-bit build
# keeps dirlist.gp.
#
##############################################################################
name dirlist.lib
longname "Dircetory List Support"
tokenchars "DLst"
tokenid 739
type library, single

library geos
library ansic
library ui

resource BitmapResource lmem, read-only, shared

export DClickGenDynamicListClass
export IndexArrayCreatePath
export IndexArrayCreateNewPath
export IndexArrayExistPath
export IndexArrayFindParentIndex
export IndexArrayCreateFileEntry
export IndexArrayAppendFile
export IndexArrayAppendSubdir
export IndexArrayIncrementSize
export IndexArrayLockEntry
export DirListEnumSubdir
export DirListExtendedEnumSubdir
export DirListEnumDirsAndFiles
export DirListGetDosIconType
export DirListGetIconType
export DirListGetIconOptr
export DirListWriteIconizedString
export DirListGetCurrentDirName
export DirListParseNameFromPath
incminor
export BargrafClass
export DirListSortFileEnumResult
incminor
export DirListToolAdjustLinkDirs
incminor
export IndexArrayAppendFileEx
export IndexArrayCreateFileEntryEx
