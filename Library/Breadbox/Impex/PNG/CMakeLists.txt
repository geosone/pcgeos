# The PNG translation library (png.geo, Breadbox): the import of a PNG file
# into a bitmap and the export of a graphics string or bitmap into one, on
# the PNG library (pnglib).  The code of the 16-bit build: Xlat/ (C) and
# API/ui.goc (the import and export option UI); the asm main
# (API/apiManager.asm) is API/pngMain.goc, which includes ui.goc.  png32.gp
# has the parameters; the 16-bit build keeps png.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_png ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_png}/../../../Trans/TransCommon)
geos_geode(png TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           ${_png}/Xlat/imp.c ${_png}/Xlat/exp.c
           GP png32.gp REV ${_png}/png.rev
           PROTOCOL 4.0
           GOC API/pngMain.goc
           GOC_DEPENDS ${_png}/API/ui.goc
           INCLUDES ${_png} ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=1
                       EXPORT_OPTIONS_EXIST=1
           OPTIONS -Wno-unused-variable -Wno-unused-but-set-variable
                   -Wno-unused-parameter)
add_dependencies(geode_png geode_pnglib geode_impex)
