##############################################################################
#
# accpnt32.gp -- the access point library (accpnt.lib) in C (Port32/ABI.md):
# the parameters of accpnt.gp for gpgeode.  The 16-bit build keeps accpnt.gp.
# The entries keep the numbers of accpnt.gp: the register routines of the
# asm that have no C routine (AccessPointGetStringProperty and its Direct
# one) are skipped, the C stubs (ACCESSPOINTX) are the C routines under a
# second entry (export x as y).
#
##############################################################################
name accpnt.lib

type library, single

longname "Access point database"
tokenchars "APNT"
tokenid 0

library	geos
library	ui
library	ansic

entry AccessPointEntry

nosort
resource AccessPointTemplate	ui-object read-only shared
resource AccessPointStrings	lmem read-only shared

#
# exported routines
#
export	AccessPointCreateEntry
export	AccessPointDestroyEntry
export	AccessPointGetType
export	AccessPointSetStringProperty
export	AccessPointSetIntegerProperty
skip	1
export	AccessPointGetIntegerProperty
export	AccessPointDestroyProperty
export	AccessPointGetEntries
export	AccessPointCompareStandardProperty
export	AccessPointCommit

#
# exported classes
#
export	AccessPointControlClass
export	AccessPointSelectorClass
skip	1

#
# C stubs
#
export	AccessPointCreateEntry as ACCESSPOINTCREATEENTRY
export	AccessPointDestroyEntry as ACCESSPOINTDESTROYENTRY
export	AccessPointGetType as ACCESSPOINTGETTYPE
export	AccessPointSetStringProperty as ACCESSPOINTSETSTRINGPROPERTY
export	AccessPointSetIntegerProperty as ACCESSPOINTSETINTEGERPROPERTY
export	AccessPointGetStringPropertyBlock as ACCESSPOINTGETSTRINGPROPERTYBLOCK
export	AccessPointGetStringPropertyBuffer as ACCESSPOINTGETSTRINGPROPERTYBUFFER
export	AccessPointGetIntegerProperty as ACCESSPOINTGETINTEGERPROPERTY
export	AccessPointDestroyProperty as ACCESSPOINTDESTROYPROPERTY
export	AccessPointGetEntries as ACCESSPOINTGETENTRIES
export	AccessPointCompareStandardProperty as ACCESSPOINTCOMPARESTANDARDPROPERTY
export	AccessPointCommit as ACCESSPOINTCOMMIT

# incminor
export	AccessPointIsEntryValid
export	AccessPointIsEntryValid as ACCESSPOINTISENTRYVALID

# incminor
export	AccessPointLock
export	AccessPointUnlock
export	AccessPointLock as ACCESSPOINTLOCK
export	AccessPointUnlock as ACCESSPOINTUNLOCK
export	AccessPointInUse
export	AccessPointInUse as ACCESSPOINTINUSE

# incminor AccessNewForMultiselection
# incminor AccessNewDirectFunctions
export	AccessPointDestroyEntryDirect
export	AccessPointSetStringPropertyDirect
export	AccessPointSetIntegerPropertyDirect
skip	1
export	AccessPointGetIntegerPropertyDirect
export	AccessPointDestroyPropertyDirect

export	AccessPointGetActivePoint
export	AccessPointSetActivePoint

export	AccessPointDestroyEntryDirect as ACCESSPOINTDESTROYENTRYDIRECT
export	AccessPointSetStringPropertyDirect as ACCESSPOINTSETSTRINGPROPERTYDIRECT
export	AccessPointSetIntegerPropertyDirect as ACCESSPOINTSETINTEGERPROPERTYDIRECT
export	AccessPointGetStringPropertyBlockDirect as ACCESSPOINTGETSTRINGPROPERTYBLOCKDIRECT
export	AccessPointGetStringPropertyBufferDirect as ACCESSPOINTGETSTRINGPROPERTYBUFFERDIRECT
export	AccessPointGetIntegerPropertyDirect as ACCESSPOINTGETINTEGERPROPERTYDIRECT
export	AccessPointDestroyPropertyDirect as ACCESSPOINTDESTROYPROPERTYDIRECT

export	AccessPointGetActivePoint as ACCESSPOINTGETACTIVEPOINT
export	AccessPointSetActivePoint as ACCESSPOINTSETACTIVEPOINT

# incminor AccessPointDialingOptions
export	AccessPointSetDialingOptions
export	AccessPointGetDialingOptions
export	AccessPointGetPhoneStringWithOptions
export	AccessPointSetDialingOptions as ACCESSPOINTSETDIALINGOPTIONS
export	AccessPointGetDialingOptions as ACCESSPOINTGETDIALINGOPTIONS
export	AccessPointGetPhoneStringWithOptions as ACCESSPOINTGETPHONESTRINGWITHOPTIONS
