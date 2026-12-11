##############################################################################
#
# config32.gp -- the configuration library, Port32 (C) build.
#
# The C port of config.gp without TOC_ONLY and DO_DOVE: the Pref classes
# (Pref/), the device lists (Toc/) and Utils/.  The entry numbers are
# those of config.gp; the C stubs of the asm (CONFIGBUILDTITLEDMONIKER,
# TOCFINDCATEGORY ...) are the same C routines under a second entry
# (export x as y).  PREFSAVEVIDEO ... had only the stub entry: they are
# PrefSaveVideo ... of config.goh under that name.
#
##############################################################################
name config.lib
longname "Configuration Library"
tokenchars "CONF"
tokenid 0
type	library, single, discardable-dgroup

library	geos
library	ui
# (the 16-bit glue imported it through colorC.def's UseLib:
# PrefColorSelectorClass's Pref level is ColorSelectorClass)
library	color
# (Port32: strcpy, strcmp, strlen ... of the C port; GEOS's C library,
# ABI.md section 13bf)
library	ansic

resource Strings	lmem read-only shared
resource TimeDateControlUI	ui-object read-only shared
resource StringData	lmem read-only shared

entry	ConfigEntry

export PrefBooleanGroupClass
export PrefClass
export PrefDialogClass
export PrefInteractionClass
export PrefItemGroupClass
export TitledGlyphClass
export PrefStringItemClass
export PrefValueClass
skip 1
export PrefDynamicListClass
export PrefTextClass
export PrefTocListClass
export PrefContainerClass
export PrefTriggerClass

export	ConfigBuildTitledMoniker
export	PrefSaveVideo as PREFSAVEVIDEO
export	PrefRestoreVideo as PREFRESTOREVIDEO
export	PrefDiscardSavedVideo as PREFDISCARDSAVEDVIDEO
export	PrefTestVideoDevice

export	TocFindCategory
export	TocNameArrayFind
export	TocNameArrayGetElement
export	TocNameArrayAdd
export	TocUpdateCategory
export	TocDBLock
export	TocAddDisk
export	TocCreateNewFile

export	TocSortedNameArrayAdd
skip	1

skip 	1
export	ConfigBuildTitledMonikerUsingToken

export	ConfigBuildTitledMoniker as CONFIGBUILDTITLEDMONIKER
export	TocFindCategory as TOCFINDCATEGORY
export	TocNameArrayFind as TOCNAMEARRAYFIND
export	TocNameArrayGetElement as TOCNAMEARRAYGETELEMENT
export	TocNameArrayAdd as TOCNAMEARRAYADD
export	TocUpdateCategory as TOCUPDATECATEGORY
export	TocDBLock as TOCDBLOCK
export	TocDBLockGetRef as TOCDBLOCKGETREF
export	TocAddDisk as TOCADDDISK
export	TocCreateNewFile as TOCCREATENEWFILE
skip 	1
export	ConfigBuildTitledMonikerUsingToken as CONFIGBUILDTITLEDMONIKERUSINGTOKEN

export	TocGetFileHandle

export	PrefControlClass
export	PrefTimeDateControlClass

export PrefPortItemClass
export PrefColorSelectorClass

export PrefIniDynamicListClass

export TocSortedNameArrayFind
export TocSortedNameArrayFind as TOCSORTEDNAMEARRAYFIND

# PrefValueZeroPadClass (DO_DOVE)
skip	1
export PrefMonthListClass
export PrefDayPickerClass
export PrefBooleanClass
