# The extended UI library (extui.lib, Breadbox): status bar, hidden
# button, table, tree and titled moniker classes; plain goc of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(extui TREE SYSTEM GP extui32.gp
           GOC HddnBtn/HddnBtn.goc StatBar/StatBar.goc Table/Table.goc
               Table/TblItemC.goc TitlMkr/TitlMkrC.goc TREE/tree.goc
               UTILS/Utils.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
