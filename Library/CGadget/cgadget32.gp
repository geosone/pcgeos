##############################################################################
#
# cgadget32.gp -- the C Interface Gadgets library (cgadget.lib) in C
# (Port32/ABI.md): the parameters of cgadget.gp for gpgeode.  The 16-bit
# build keeps cgadget.gp.
#
##############################################################################
##############################################################################
#
# cgadget32.gp -- the parameters of cgadget.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of cgadget.gp.  The 16-bit build keeps cgadget.gp.
#
##############################################################################
name cgadget.lib

library geos
library ui
library ansic

type library, single

longname	"C Interface Gadgets"
tokenchars	"CXGD"
tokenid		0

resource DateInputUI			ui-object read-only shared
resource TimeInputUI			ui-object read-only shared
resource ControlStrings 		lmem


export	RepeatTriggerClass
export	DateInputClass
export	TimeInputClass
export	DateInputTextClass
export	TimeInputTextClass



