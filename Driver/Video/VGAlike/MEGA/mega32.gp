##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	EGA monochrome video driver
# FILE:		mega32.gp
#
# DESCRIPTION:	The EGA monochrome driver of mega.gp in C (dos32):
#		640x350 in 2 colors, BIOS mode 0Fh, plane 0.  The device
#		names are the driver's own data (DriverDevices).
#
##############################################################################
name	mega.drvr
type	driver, single, system
library	geos
longname	"MEGA Driver"
tokenchars	"VIDD"
tokenid		0
