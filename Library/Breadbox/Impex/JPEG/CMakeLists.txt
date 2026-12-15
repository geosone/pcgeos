# The Jpeg translation library (jpeg.geo, Breadbox): the import of a JPEG
# file into a 24 bit bitmap and the export of a graphics string or bitmap
# into one, over the IJG library (ijgjpeg).  The goc of the 16-bit build,
# with the asm main (Main/mainManager.asm: the entry points, the format,
# the export UI of manager.ui) in Main/jpegMain.goc.  The library has
# global variables (the palette of the export), so a semaphore is around
# its C code (TransCommon/transSemaphore.c).  jpeg32.gp has the
# parameters; the 16-bit build keeps jpeg.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_jpeg ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_jpeg}/../../../Trans/TransCommon)
# (the code of the 16-bit build: variables it does not use)
set_source_files_properties(${_jpeg}/Graph/quant.c
  PROPERTIES COMPILE_OPTIONS "-w")
geos_geode(jpeg TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           ${_jpeg}/Graph/quant.c
           GP jpeg32.gp REV ${_jpeg}/jpeg.rev
           PROTOCOL 4.0
           GOC Main/jpegMain.goc Xlat/impjpeg.goc Xlat/exjpeg.goc
               Palette/palette.goc
           GOC_DEPENDS ${_jpeg}/Palette/palette.goh ${_jpeg}/Graph/quant.h
           INCLUDES ${_jpeg} ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=1
           OPTIONS -Wno-unused-variable -Wno-unused-but-set-variable)
add_dependencies(geode_jpeg geode_ijgjpeg geode_impex)
