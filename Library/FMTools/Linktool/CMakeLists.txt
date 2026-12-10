# The link creation tool of GeoManager (linktool.geo, "Create Link") in
# C, beside the asm: one .goc per asm file.  linktool32.gp has the
# parameters; the 16-bit build keeps linktool.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(linktoolUI ${CMAKE_CURRENT_SOURCE_DIR}/linktool.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/linktool.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(linktool TREE SYSTEM/FILEMGR GP linktool32.gp
           GOC linktoolManager.goc linktoolTool.goc linktoolText.goc
               linktoolEntry.goc ${linktoolUI_UI_GOC}
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/linktool.goh
                       ${linktoolUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${linktoolUI_UI_DIR})
