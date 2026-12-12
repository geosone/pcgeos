# What the video drivers share (beside the vidcom*.asm); compiled into
# each driver.
geos_sources(vidcom
  vidcomEntry.c vidcomInfo.c vidcomExclBounds.c vidcomOutput.c vidcomLine.c vidcomRaster.c
  vidcomPolygon.c vidcomRegion.c vidcomPutLine.c vidcomChars.c vidcomFont.c
  vidcomXOR.c vidcomUnder.c vidcomPalette.c vidcomVariable.c vidcomUtils.c
  vidcomDither.c)
