##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	SVGA video driver
# FILE:		svga32.gp
#
# DESCRIPTION:	The Super VGA 16-color driver of svga.gp in C (dos32):
#		800x600 in 16 colors, by the VESA BIOS or a chipset's.
#		The device names are the driver's own data
#		(DriverDevices).
#
##############################################################################
name	svga.drvr
type	driver, single, system
library	geos
longname	"Super VGA 800x600 16-clr"
tokenchars	"VIDD"
tokenid		0
