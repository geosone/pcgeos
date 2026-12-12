##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	Hercules video driver
# FILE:		hgc32.gp
#
# DESCRIPTION:	The driver of hgc.gp in C (dos32): 720x348 in 2 colors, the 6845 programmed.
#		The device names are the driver's own data (DriverDevices).
#
##############################################################################
name	hgc.drvr
type	driver, single, system
library	geos
longname	"Hercules Monochrome Driver"
tokenchars	"VIDD"
tokenid		0
