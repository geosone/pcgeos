##############################################################################
#
# ircomm32.gp -- the IrCOMM driver, Port32 (C) build.
#
# The C port of ircomm.gp (IrCOMM/*.c, PortEmulator/*.c): a serial driver
# whose port is an IrCOMM connection over TinyTP.  The driver's process
# class (IrCommProcessClass) is a plain thread here.  Port32/ABI.md 13ii.
#
##############################################################################
name	ircomm.drvr
type	driver, single
library	geos
library	stream
library	netutils
library	irlmp
longname	"IrCOMM Driver"
tokenchars	"IRCM"
tokenid		0
