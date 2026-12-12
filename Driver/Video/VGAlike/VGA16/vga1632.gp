##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	VGA16 video driver
# FILE:		vga1632.gp
#
# DESCRIPTION:	The VESA 64K-color driver of vga16.gp in C (dos32): the
#		VESA modes with their linear frame buffer.  No hostif
#		library, the device names are the driver's own data.
#
##############################################################################
name	vga16.drvr
type	driver, single, system
library	geos
longname	"VESA 64K-color SVGA Driver"
tokenchars	"VIDD"
tokenid		0
