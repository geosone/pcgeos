# The screen saver "Tiles" (tiles.geo, SYSTEM/SAVERS) in C: tiles.goc beside
# tiles.asm, the application object of tiles.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(tilesObjs ${CMAKE_CURRENT_SOURCE_DIR}/tiles.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/tilesInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(tiles TREE SYSTEM/SAVERS GP tiles32.gp REV tiles.rev
           GOC tiles.goc ${tilesObjs_UI_GOC}
           GOC_DEPENDS ${tilesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tilesInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${tilesObjs_UI_DIR})

add_subdirectory(TilesPref)
