# The monochrome part the CGA, MCGA, HGC, AT&T 6300 and double-scan CGA
# drivers share (beside the dumbcom*.asm); compiled into each of them,
# on the C vidcom.  dumbcomDevInfo.c takes the driver's constants from
# its header (DUMB_DRIVER_H).
geos_sources(dumbcom
  dumbcomDevInfo.c dumbcomOutput.c dumbcomPalette.c dumbcomPointer.c
  dumbcomUtils.c)
