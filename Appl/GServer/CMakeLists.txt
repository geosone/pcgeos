# The Gopher server (gserver.app): the server threads on the socket library
# and gopher.lib's parser; gserver32.gp has the parameters.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(gserver TREE "WORLD" GP gserver32.gp
           GOC gserver.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(gserver geode_gopher geode_socket)
