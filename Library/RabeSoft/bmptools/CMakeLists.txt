# The RabeSoft bitmap tool library (bmptools.geo): bitmaps in VM files,
# dragging, the clipboard, masks, scaling, color reduction.  bmptools32.gp
# has the parameters (the entries have the C names there); the 16-bit
# build keeps bmptools.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_b ${CMAKE_CURRENT_SOURCE_DIR}/Code)
geos_geode(bmptools TREE SYSTEM GP bmptools32.gp REV bmptools.rev
           GOC Code/access.goc Code/bmptools.goc Code/disptool.goc
               Code/floyd.goc Code/mask.goc Code/mediancut.goc
               Code/moretool.goc Code/replace.goc Code/scaleImage.goc
               Code/shiftImage.goc Code/transform.goc
           GOC_DEPENDS ${_b}/rtools.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_b} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-implicit-fallthrough)
