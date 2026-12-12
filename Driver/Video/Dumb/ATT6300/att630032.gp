##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	AT&T 6300 video driver
# FILE:		att630032.gp
#
# DESCRIPTION:	The driver of att6300.gp in C (dos32): 640x400 in 2 colors, BIOS mode 40h.
#		The device names are the driver's own data (DriverDevices).
#
##############################################################################
name	att6300.drvr
type	driver, single, system
library	geos
longname	"ATT6300 Monochrome Driver"
tokenchars	"VIDD"
tokenid		0
