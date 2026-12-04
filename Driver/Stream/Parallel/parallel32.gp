##############################################################################
#
# parallel32.gp -- the parallel driver, Port32 (C) build.
#
# The C port of parallel.gp (parallelMain.c, parallelInit.c,
# parallelInt.c): dos32 drives the printer ports, the other hosts write
# to the devices or files of [parallel] deviceN through ghal_parallel
# (Port32/ABI.md section 13aw).  The stream driver is linked as a
# library (strDrInt.h).
#
##############################################################################
name	parallel.drvr
type	driver, single
library	geos
library	stream
longname	"Parallel Driver"
tokenchars	"STRD"
tokenid		0
