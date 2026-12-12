##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	VGA15 video driver
# FILE:		vga1532.gp
#
# DESCRIPTION:	The VESA 32K-color driver of vga15.gp in C (dos32): the
#		VESA modes with their linear frame buffer.  No hostif
#		library, the device names are the driver's own data.
#
##############################################################################
name	vga15.drvr
type	driver, single, system
library	geos
longname	"VESA 32K-color SVGA Driver"
tokenchars	"VIDD"
tokenid		0
