##############################################################################
#
# wfwlib32.gp -- the parameters of wfwlib.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps wfwlib.gp.
#
##############################################################################
name wfwlib.lib
longname "Word 8 Core Library"
tokenchars "WFWL"
tokenid 16431
type    library, single
library	geos
library text
library ansic
library sstor

export WFWImport
