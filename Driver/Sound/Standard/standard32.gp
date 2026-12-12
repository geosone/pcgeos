##############################################################################
#
# standard32.gp -- the standard sound driver (the PC speaker), Port32 (C)
# build.
#
# The C port of standard.gp (standardStrategy.c, pcCode.c): the 8253's
# timer 2 and the 8255 through ghal_io.  dos32 only.
#
##############################################################################
name	standardsound.drvr
longname	"Standard Sound Driver"
type	driver, single
tokenchars	"SNDD"
tokenid		0
library	geos
