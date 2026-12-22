##############################################################################
#
# bsd8st_32.gp -- the BestSound Sound Blaster Pro driver, Port32 (C) build.
#
# The C port of bsd8st.gp (bs*.c): the DSP, the mixer, the FM chip and the
# board's interrupt through ghal_io and GHAL_IRQ_HW, the secondary
# buffer in conventional memory (8-bit samples, stereo in the high speed
# mode), the DMA driver (dosreal.geo) loaded at
# run time.  The stream driver is linked as a library (strDrInt.h).
# dos32 only.
#
##############################################################################
name	bsd8st.drvr
longname	"Soundblaster Pro driver"
type	driver, single
tokenchars	"SNDD"
tokenid		0
library	geos
library	stream
