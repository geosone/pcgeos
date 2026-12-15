# The Breadbox GIF translation library on the GIF library (giflib): the
# import of a GIF file into a bitmap and the export of a graphics string
# or bitmap into one.  Built as bbgif.geo: the stock GIF translator
# (Library/Trans/Graphics/Bitmap/Gif) is gif.geo and the 16-bit gif.gp of
# both names the library "gif.lib".  The code of the 16-bit build: XLAT/
# (goc); the asm main and manager.ui are API/gifMain.goc.  bbgif32.gp has
# the parameters; the 16-bit build keeps gif.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_g ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_g}/../../../Trans/TransCommon)
geos_geode(bbgif TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           GP bbgif32.gp REV ${_g}/gif.rev
           PROTOCOL 4.0
           GOC API/gifMain.goc XLAT/IMPGIF.goc XLAT/EXPGIF.goc
           INCLUDES ${_g} ${_g}/../../Giflib ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=1
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_bbgif geode_giflib geode_extgraph geode_impex)
