# The bitmap metafile library (dib.geo) in C, beside the asm (Import/,
# Export/ and the manager files dibManager-style includes there): the
# import of a DIB file into a huge bitmap and the export of a graphics
# string or a huge bitmap into a DIB file.  The bitmap translation
# libraries (bmp, pcx, ...) make a DIB of their format and call it.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_dib ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(dib TREE SYSTEM/IMPEX
           GP dib32.gp REV dib.rev
           PROTOCOL 4.0
           GOC Import/importMain.goc Import/importDIB.goc
               Export/exportMain.goc Export/exportDIB.goc
           GOC_DEPENDS ${_dib}/dibGeode.h
           INCLUDES ${_dib})
