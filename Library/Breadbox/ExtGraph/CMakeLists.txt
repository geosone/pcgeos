# The extended graphics library (extgraph.geo, Breadbox): palettes from
# gstrings, bitmap mosaics, rotation and flipping.  The C of the 16-bit
# build; the asm thunk around GrParseGString is C in PAL/pal.c.
# extgraph32.gp has the parameters; the 16-bit build keeps extgraph.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(extgraph TREE SYSTEM
           ${CMAKE_CURRENT_SOURCE_DIR}/PAL/pal.c
           ${CMAKE_CURRENT_SOURCE_DIR}/BMP/bmp.c
           ${CMAKE_CURRENT_SOURCE_DIR}/BMP/bmpRotate.c
           ${CMAKE_CURRENT_SOURCE_DIR}/EXTGR/extgr.c
           GP extgraph32.gp REV ${CMAKE_CURRENT_SOURCE_DIR}/extgraph.rev
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
