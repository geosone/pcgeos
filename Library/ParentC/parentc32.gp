##############################################################################
#
# parentc32.gp -- the parental control library (parentc.lib) in C, for
# Port32 (Port32/ABI.md 13cp).  The 16-bit build keeps parentc.gp; the
# entries are its, in its order: the asm's register routines are the C
# routines of parentc.goh under their names, and so are the C stubs.
#
##############################################################################
name parentc.lib
longname "Parental Control Library"
tokenchars "pclb"
tokenid 0
type	library, single

library	geos
library	ui
library	text
library config
library	ansic

nosort
resource PCControlPasswordUI	ui-object read-only shared
resource PCControlWebSiteUI	ui-object read-only shared
resource PCControlCheckPasswordUI	ui-object read-only shared
resource PCControlStrings	lmem read-only shared
resource IconMonikerResource	lmem read-only shared

export	ParentalControlClass
export	WWWDynamicListClass
export	ModifyPrefTextClass
export	WWWSiteTextClass

export	ParentalControlGetAccessInfo
export	ParentalControlSetAccessInfo
export	ParentalControlEnsureOpenData as PCEnsureOpenData
export	ParentalControlCloseData as PCCloseData
export	ParentalControlFindURL as PCFindURL
export	ParentalControlStoreURL as PCStoreURLs
export	ParentalControlDeleteURL as PCDataDeleteItem
export	ParentalControlGetAccessInfo as PARENTALCONTROLGETACCESSINFO
export	ParentalControlSetAccessInfo as PARENTALCONTROLSETACCESSINFO
export	ParentalControlEnsureOpenData as PARENTALCONTROLENSUREOPENDATA
export	ParentalControlCloseData as PARENTALCONTROLCLOSEDATA
export	ParentalControlFindURL as PARENTALCONTROLFINDURL
export	ParentalControlStoreURL as PARENTALCONTROLSTOREURL
export	ParentalControlDeleteURL as PARENTALCONTROLDELETEURL
