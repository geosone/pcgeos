# The native PDF backend (pdf.lib, "Native PDF Translation") in C: the
# C sources of the 16-bit build, and pdfStream.c for pdfStream.asm (the
# stream write and the kernel's GState and font driver).  The PDF
# printer driver (Driver/Printer/PDF) imports it.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_pdf ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(pdf TREE SYSTEM
           ${_pdf}/pdfWriter.c ${_pdf}/pdfShape.c ${_pdf}/pdfImage.c
           ${_pdf}/pdfBitmap.c ${_pdf}/pdfGeos.c ${_pdf}/pdfStream.c
           ${_pdf}/pdfRaster.c ${_pdf}/pdfFont.c
           GP pdf32.gp REV ${_pdf}/pdf.rev
           INCLUDES ${_pdf}
           # (the Watcom code resources, #pragma Code, mean nothing to gcc)
           OPTIONS -Wno-unknown-pragmas)
