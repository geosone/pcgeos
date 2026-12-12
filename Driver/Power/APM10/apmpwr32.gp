##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	APM 1.0 power management driver
# FILE:		apmpwr32.gp
#
# DESCRIPTION:	apmpwr.gp for the C driver (../APMCommon with
#		APM_MINOR_VERSION 0, dos32); the 16-bit build keeps
#		apmpwr.gp.
#
##############################################################################
name apmpwr.drvr
longname "APM 1.0 Power Management"
type	driver, single, system
tokenchars "PWRD"
tokenid 0
library	geos
library	ui	noload
resource StringsUI lmem read-only shared
