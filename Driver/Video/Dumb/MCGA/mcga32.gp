##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	MCGA video driver
# FILE:		mcga32.gp
#
# DESCRIPTION:	The driver of mcga.gp in C (dos32): 640x480 in 2 colors, BIOS mode 11h.
#		The device names are the driver's own data (DriverDevices).
#
##############################################################################
name	mcga.drvr
type	driver, single, system
library	geos
longname	"MCGA Driver"
tokenchars	"VIDD"
tokenid		0
