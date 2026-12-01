##############################################################################
#
# spell32.gp -- the spell check library, Port32 (C) build (spellInt.goh).
#
# The entry numbers are those of spell.gp.  The asm routines took
# registers; their C stubs (ICCHECKWORD ...) are the C routines under
# further entries.
#
##############################################################################
name	spell.lib
type	library, single
entry	SpellEntry
library	geos
library	ui
library	text
longname	"Spell Check Library"
tokenchars	"SPLL"
tokenid		0
nosort

resource Strings lmem read-only shared
resource EditUserDictControlUI ui-object read-only shared
resource SpellControlToolboxUI ui-object read-only shared
resource AppTCMonikerResource lmem read-only shared
resource SpellControlUI ui-object read-only shared
resource ControlStrings lmem read-only shared
resource ThesControlUI ui-object read-only shared
resource ThesControlToolboxUI ui-object read-only shared
resource ThesStrings lmem read-only shared

export	ICCheckWord
export	ICGetTextOffsets
export	ICGetErrorFlags
export	ICResetSpellCheck

export	ICCheckForEmbeddedPunctuation
export	ICGetLanguage
export	ICInit
export	ICExit
export	ICSpl
export	ICGetAlternate
export	ICIgnore
export	ICAddUser
export	ICDeleteUser
export	ICBuildUserList
export	ICUpdateUser
export	ICResetIgnore
export	ICGetNumAlts
export	ICSetTask
export	ICStopCheck

export	Hyphenate

export	ThesControlClass
export	SpellControlClass
export	EditUserDictionaryControlClass
export	SuggestListClass

incminor

export	ThesaurusGetMeanings
export	ThesaurusGetSynonyms
export	ThesaurusGetMeanings as THESAURUSGETMEANINGS
export	ThesaurusGetSynonyms as THESAURUSGETSYNONYMS

export	ICCheckWord as ICCHECKWORD
export	ICGetTextOffsets as ICGETTEXTOFFSETS
export	ICGetErrorFlags as ICGETERRORFLAGS
export	ICResetSpellCheck as ICRESETSPELLCHECK

export	ICCheckForEmbeddedPunctuation as ICCHECKFOREMBEDDEDPUNCTUATION
export	ICGetLanguage as ICGETLANGUAGE
export	ICInit as ICINIT
export	ICExit as ICEXIT
export	ICSpl as ICSPL
export	ICGetAlternate as ICGETALTERNATE
export	ICIgnore as ICIGNORE
export	ICAddUser as ICADDUSER
export	ICDeleteUser as ICDELETEUSER
export	ICBuildUserList as ICBUILDUSERLIST
export	ICUpdateUser as ICUPDATEUSER
export	ICResetIgnore as ICRESETIGNORE
export	ICGetNumAlts as ICGETNUMALTS
export	ICSetTask as ICSETTASK
export	ICStopCheck as ICSTOPCHECK

# HYPHENATE
skip	1

incminor

export	ICGetAnagrams
export	ICGetWildcards

export	ICGetAnagrams as ICGETANAGRAMS
export	ICGetWildcards as ICGETWILDCARDS
