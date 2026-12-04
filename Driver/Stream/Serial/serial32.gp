##############################################################################
#
# serial32.gp -- the serial driver, Port32 (C) build.
#
# The C port of serial.gp (serialMain.c, serialInit.c, serialInt.c,
# serialHighSpeed.c): dos32 programs the UARTs, the other hosts use the
# host devices of [serial] deviceN through ghal_serial (Port32/ABI.md
# section 13aw).  The streams are the stream driver's, linked as a
# library (strDrInt.h).
#
##############################################################################
name	serial.drvr
type	driver, single
library	geos
library	stream
longname	"Serial Driver"
tokenchars	"STRD"
tokenid		0
