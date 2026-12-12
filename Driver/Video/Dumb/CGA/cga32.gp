##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	CGA video driver
# FILE:		cga32.gp
#
# DESCRIPTION:	The CGA driver of cga.gp in C (dos32): 640x200 in 2
#		colors, BIOS mode 6.  The device names are the driver's
#		own data (DriverDevices).
#
##############################################################################
name	cga.drvr
type	driver, single, system
library	geos
longname	"CGA Driver"
tokenchars	"VIDD"
tokenid		0
