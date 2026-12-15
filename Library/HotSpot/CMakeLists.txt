# The HotSpot library (hotspot.geo): hot spots over a grobj body, their
# text, and the spline guardian.  goc of the 16-bit build; hotspot32.gp
# has the parameters, the 16-bit build keeps hotspot.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(hotspot TREE SYSTEM GP hotspot32.gp
           REV ${CMAKE_CURRENT_SOURCE_DIR}/hotspot.rev
           GOC genHS.goc headbody.goc hotspot.goc hstext.goc hstextHS.goc
               hsutils.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
