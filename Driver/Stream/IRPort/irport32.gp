##############################################################################
#
# irport32.gp -- the IR port driver, Port32 (C) build.
#
# The C port of irport.gp (irportMain.c): a stream driver whose port is a
# printer reached over IrDA.  Port32/ABI.md 13ii.
#
##############################################################################
name	irport.drvr
type	driver, single
library	geos
library	stream
library	netutils
library	irlmp
longname	"IR Port Driver"
tokenchars	"STRD"
tokenid		0
