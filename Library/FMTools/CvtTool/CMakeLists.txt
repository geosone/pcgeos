# The 1.X document upgrade tool of GeoManager (cvttool.geo, "Upgrade
# 1.X Document") in C, beside the asm: one .goc per asm file.
# cvttool32.gp has the parameters; the 16-bit build keeps cvttool.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(cvttoolUI ${CMAKE_CURRENT_SOURCE_DIR}/cvttool.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/cvttool.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(cvttool TREE SYSTEM/FILEMGR GP cvttool32.gp
           GOC cvttoolManager.goc cvttoolTool.goc ${cvttoolUI_UI_GOC}
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cvttool.goh
                       ${cvttoolUI_UI_GOH}
                       ${CMAKE_SOURCE_DIR}/CInclude/Internal/convert.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${cvttoolUI_UI_DIR})
