# The meta drawing layer (meta.lib, Breadbox: the converters of V-Convert and
# its CGM/HPGL translator): the C of the 16-bit build for 32 bits, over GrObj.
# Port32/ABI.md 13ej.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(meta TREE SYSTEM GP meta32.gp
           GOC meta/meta.goc CGM/cgm.goc CGM/cgmraw.goc HPGL/hpgl.goc
               splineop/splineop.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/CGM
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
