# ibms.lib (Breadbox, index based memory) on Port32: the code is in the .goh files of source/routines; ibms32.gp has the parameters.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ibms TREE SYSTEM GP ibms32.gp REV ibms.rev GOC source/ibms1.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
