##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	Empty power management driver
# FILE:		nopower32.gp
#
# DESCRIPTION:	nopower.gp for the C driver (nopower.c): no pcmcia
#		library (not in the port); the 16-bit build keeps
#		nopower.gp.
#
##############################################################################
name nopower.drvr
longname "Empty Power Management Driver"
type	driver, single, system
tokenchars "PWRD"
tokenid 0
library	geos
library ui noload
resource StringsUI lmem read-only shared
