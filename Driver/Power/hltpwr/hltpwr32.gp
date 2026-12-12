##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	HLT power management driver
# FILE:		hltpwr32.gp
#
# DESCRIPTION:	hltpwr.gp for the C driver (hltpwr.c, dos32); the 16-bit
#		build keeps hltpwr.gp.
#
##############################################################################
name hltpwr.drvr
longname "HLT Power Management Driver"
type	driver, single, system
tokenchars "PWRD"
tokenid 0
library	geos
