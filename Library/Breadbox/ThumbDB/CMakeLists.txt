# thumbdb.lib (Breadbox) on Port32: the C of the 16-bit build; thumbdb32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(thumbdb TREE SYSTEM GP thumbdb32.gp REV thumbdb.rev Main/thumbdb.c
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
