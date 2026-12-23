# The WebP translation library (webp.geo): the import of a lossy WebP file
# into a 24 bit bitmap over the decoder of webplib (Library/WebpLib); the
# export is refused, as in the 16-bit build.  Xlat/imp.c is the C of the
# 16-bit build, with the asm main (API/apiManager.asm: the entry points and
# the format) in API/apiManager.goc.  webp32.gp has the parameters; the
# 16-bit build keeps webp.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_w ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_w}/../../../TransCommon)
geos_geode(webp TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           Xlat/imp.c
           GP webp32.gp
           PROTOCOL 4.0
           GOC API/apiManager.goc
           INCLUDES ${_w} ${_w}/../../../../WebpLib ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=0)
geos_geode_depends(webp geode_webplib)
geos_geode_depends(webp geode_impex)
