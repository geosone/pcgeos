# The Gopher client (gclient.app): the process, the UI, the gopher object
# (GClientClass) on gopher.lib, the history list and the navigation
# controller of navigate.lib; gclient32.gp has the parameters.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(gclient TREE "WORLD" GP gclient32.gp
           GOC process.goc ui.goc gClientC.goc gClientHistory.goc gClientUtil.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode_depends(gclient geode_gopher geode_navigate geode_socket)
