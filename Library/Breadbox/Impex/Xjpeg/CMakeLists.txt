# The XJpeg translation library (xjpeg.geo, Breadbox): the import of a
# JPEG file into a 24 bit bitmap over the fast decoder (fjpeg); the
# export is the stub of the 16-bit build.  The goc of the 16-bit build,
# with the asm main (Main/mainManager.asm: the entry points, the format,
# the export UI of MANAGER.UI) in Main/xjpegMain.goc.  xjpeg32.gp has the
# parameters; the 16-bit build keeps xjpeg.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_x ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_x}/../../../Trans/TransCommon)
geos_geode(xjpeg TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           GP xjpeg32.gp
           PROTOCOL 4.0
           GOC Main/xjpegMain.goc Xlat/IMPJPEG.GOC
           INCLUDES ${_x} ${_x}/../../Fjpeg ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=1
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_xjpeg geode_fjpeg geode_impex)
