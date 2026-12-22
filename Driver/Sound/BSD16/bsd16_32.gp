##############################################################################
#
# bsd16_32.gp -- the BestSound Sound Blaster 16 driver, Port32 (C) build.
#
# The C port of bsd16.gp (bs*.c): the DSP, the mixer, the FM chip and the
# board's interrupt through ghal_io and GHAL_IRQ_HW, the secondary
# buffer in conventional memory, the DMA driver (dosreal.geo) loaded at
# run time.  The stream driver is linked as a library (strDrInt.h).
# dos32 only.
#
##############################################################################
name	bsd16.drvr
longname	"Soundblaster 16 driver"
type	driver, single
tokenchars	"SNDD"
tokenid		0
library	geos
library	stream
