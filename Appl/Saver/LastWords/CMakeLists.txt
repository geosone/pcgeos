# The Last Words screen saver (lastword.geo, SYSTEM/SAVERS): already C
# (lastwords.goc); its options are ../LWPref.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(lastword FILE lastword TREE SYSTEM/SAVERS GP lastwords32.gp
           REV lastwords.rev GOC lastwords.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lastwords.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
