# The SVG library (svglib.geo): the import of an SVG file into a graphics
# string (Import/), the export of a graphics string into an SVG file
# (Export/), and the check of a file's header.  The goc and C of the
# 16-bit build (its Makefile: IMPORT and EXPORT).  svglib32.gp has the
# parameters (the entries have the C names there); the 16-bit build keeps
# svglib.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_svg ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(svglib TREE SYSTEM
           ${_svg}/Import/svgDash.c ${_svg}/Import/svgPathSyntax.c
           ${_svg}/Import/svgRendererCore.c ${_svg}/Export/svgWriter.c
           GP svglib32.gp REV ${_svg}/svglib.rev
           GOC Import/dbglog.goc Import/svg.goc Import/svgApi.goc
               Import/svgGeom.goc Import/svgParse.goc Import/svgPath.goc
               Import/svgRenderer.goc Import/svgShape.goc Import/svgStyle.goc
               Import/svgTransform.goc Import/svgUtil.goc Import/svgView.goc
               Export/svgExport.goc Export/svgExportDecode.goc
               Export/svgExportWriter.goc
           INCLUDES ${_svg} ${_svg}/Import ${_svg}/Export
           OPTIONS -Wno-unused-parameter -Wno-unused-but-set-variable -Wno-unused-variable)
