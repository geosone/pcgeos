##############################################################################
#
# sblaster32.gp -- the Sound Blaster driver, Port32 (C) build.
#
# The C port of sblaster.gp (soundblaster*.c): the DSP, the FM chip and
# the board's interrupt through ghal_io and GHAL_IRQ_HW, the DMA driver
# (dosreal.geo) loaded at run time.  The stream driver is linked as a
# library (strDrInt.h).  dos32 only.
#
##############################################################################
name	sblaster.drvr
longname	"Sound Blaster Driver"
type	driver, single
tokenchars	"SNDD"
tokenid		0
library	geos
library	stream
