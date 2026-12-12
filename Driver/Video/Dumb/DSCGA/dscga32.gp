##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	double-scan CGA video driver
# FILE:		dscga32.gp
#
# DESCRIPTION:	The driver of dscga.gp in C (dos32): 640x400 in 2 colors, BIOS mode 40h.
#		The device names are the driver's own data (DriverDevices).
#
##############################################################################
name	dscga.drvr
type	driver, single, system
library	geos
longname	"Double-Scan CGA"
tokenchars	"VIDD"
tokenid		0
