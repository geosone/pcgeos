##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	VGA8 video driver
# FILE:		vga832.gp
#
# DESCRIPTION:	The VESA 256-color driver of vga8.gp in C (dos32): the
#		VESA modes 101h, 103h, 105h, 107h, with their linear frame
#		buffer where the BIOS has one.  The device names are the
#		driver's own data (DriverDevices).
#
##############################################################################
name	vga8.drvr
type	driver, single, system
library	geos
longname	"VESA 256-color SVGA Driver"
tokenchars	"VIDD"
tokenid		0
