##############################################################################
#
# dosreal32.gp -- the DOS DMA driver, Port32 (C) build.
#
# The C port of dosreal.gp (dosrealStrategy.c, dosrealDMA.c): the 8237
# DMA controllers of the PC through ghal_io, for the Sound Blaster
# driver.  dos32 only.
#
##############################################################################
name	dosrdma.lib
type	driver, single
library	geos
longname	"DOS-Real mode DMA Driver"
tokenchars	"DMAD"
tokenid		0
