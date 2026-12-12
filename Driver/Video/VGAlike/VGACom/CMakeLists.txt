# The planar 16-color part the VGA and SuperVGA drivers share (beside
# the vgacom*.asm); compiled into each of them, on the C vidcom.
geos_sources(vgacom
  vgacomOutput.c vgacomPointer.c vgacomUtils.c)
