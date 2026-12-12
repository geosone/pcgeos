##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	VGA video driver
# FILE:		vga32.gp
#
# DESCRIPTION:	The standard VGA driver of vga.gp in C (dos32): 640x480
#		in 16 colors, BIOS mode 12h.  The device names are the
#		driver's own data (DriverDevices).
#
##############################################################################
name	vga.drvr
type	driver, single, system
library	geos
longname	"Standard VGA Driver"
tokenchars	"VIDD"
tokenid		0
