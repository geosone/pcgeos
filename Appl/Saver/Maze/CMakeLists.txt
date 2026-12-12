# The screen saver "Maze" (maze.geo, SYSTEM/SAVERS) in C: maze.goc,
# mazeScreenSave.goc and mzsolve.goc beside their asm files, the
# application object of maze.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(mazeObjs ${CMAKE_CURRENT_SOURCE_DIR}/maze.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/mazeInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(maze TREE SYSTEM/SAVERS GP maze32.gp REV maze.rev
           GOC maze.goc mazeScreenSave.goc mzsolve.goc ${mazeObjs_UI_GOC}
           GOC_DEPENDS ${mazeObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/mazeInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${mazeObjs_UI_DIR})

add_subdirectory(MazePref)
