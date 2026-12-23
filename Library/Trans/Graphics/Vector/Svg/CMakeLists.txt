# The SVG translation library (svg.geo): an SVG file into a graphics
# string and a graphics string into an SVG file, over svglib (Library/
# SvgLib).  svgAdapter.goc is the goc of the 16-bit build, with the asm
# main (svgManager.asm: the entry points and the format) in
# svgManager.goc.  svg32.gp has the parameters; the 16-bit build keeps
# svg.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_s ${CMAKE_CURRENT_SOURCE_DIR})
set(_trans_common ${_s}/../../../TransCommon)
geos_geode(svg TREE SYSTEM/IMPEX
           ${_trans_common}/transSemaphore.c ${_trans_common}/transUI.c
           GP svg32.gp
           PROTOCOL 4.0
           GOC svgManager.goc svgAdapter.goc
           INCLUDES ${_s} ${_trans_common}
           DEFINITIONS REENTRANT_CODE=0 IMPORT_OPTIONS_EXIST=0
                       EXPORT_OPTIONS_EXIST=0)
geos_geode_depends(svg geode_svglib)
geos_geode_depends(svg geode_impex)
