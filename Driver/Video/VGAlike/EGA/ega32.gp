##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	EGA video driver
# FILE:		ega32.gp
#
# DESCRIPTION:	The EGA driver of ega.gp in C (dos32): 640x350 in 16
#		colors on the planar VGACom part.  The device names are
#		the driver's own data.
#
##############################################################################
name	ega.drvr
type	driver, single, system
library	geos
longname	"EGA Driver"
tokenchars	"VIDD"
tokenid		0
