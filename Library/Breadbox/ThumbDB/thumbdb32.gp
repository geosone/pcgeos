##############################################################################
#
# thumbdb32.gp -- the parameters of thumbdb.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps thumbdb.gp.
#
##############################################################################
name thumbdb.lib
longname "Thumbnail Library"
type library, single
entry ThumbEntry
tokenchars "tmDB"
tokenid    16431
library geos
library ansic

export ThumbCreateItem
export ThumbFindItem
export ThumbDrawItem
export ThumbRemoveItem
