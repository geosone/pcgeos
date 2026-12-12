##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	VGA24 video driver
# FILE:		vga2432.gp
#
# DESCRIPTION:	The VESA TrueColor driver of vga24.gp in C (dos32): the
#		VESA modes with their linear frame buffer.  No hostif
#		library, the device names are the driver's own data.
#
##############################################################################
name	vga24.drvr
type	driver, single, system
library	geos
longname	"VESA TrueColor SVGA Driver"
tokenchars	"VIDD"
tokenid		0
