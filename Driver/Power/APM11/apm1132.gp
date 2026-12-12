##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	APM 1.1 power management driver
# FILE:		apm1132.gp
#
# DESCRIPTION:	apm11.gp for the C driver (../APMCommon, dos32); the
#		16-bit build keeps apm11.gp.
#
##############################################################################
name apm11.drvr
longname "APM 1.1 Power Management"
type	driver, single, system
tokenchars "PWRD"
tokenid 0
library	geos
library	ui	noload
resource StringsUI lmem read-only shared
