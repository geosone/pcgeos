# The Sand screen saver (sand.geo, SYSTEM/SAVERS) in C: sand.goc beside
# sand.asm, the application object of sand.ui (uic -g); the options
# module in SandPref.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(sandObjs ${CMAKE_CURRENT_SOURCE_DIR}/sand.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/sandInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(sand TREE SYSTEM/SAVERS GP sand32.gp REV sand.rev
           GOC sand.goc ${sandObjs_UI_GOC}
           GOC_DEPENDS ${sandObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/sandInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${sandObjs_UI_DIR})
add_subdirectory(SandPref)
