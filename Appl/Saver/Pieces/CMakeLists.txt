# The screen saver "Pieces" (pieces.geo, SYSTEM/SAVERS) in C: pieces.goc beside
# pieces.asm, the application object of pieces.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(piecesObjs ${CMAKE_CURRENT_SOURCE_DIR}/pieces.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/piecesInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(pieces TREE SYSTEM/SAVERS GP pieces32.gp REV pieces.rev
           GOC pieces.goc ${piecesObjs_UI_GOC}
           GOC_DEPENDS ${piecesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/piecesInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${piecesObjs_UI_DIR})

add_subdirectory(PiecesPref)
