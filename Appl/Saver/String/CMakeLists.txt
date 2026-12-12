# The screen saver "String Art" (string.geo, SYSTEM/SAVERS) in C: string.goc beside
# string.asm, the application object of string.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(stringObjs ${CMAKE_CURRENT_SOURCE_DIR}/string.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/stringInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(string TREE SYSTEM/SAVERS GP string32.gp REV string.rev
           GOC string.goc ${stringObjs_UI_GOC}
           GOC_DEPENDS ${stringObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/stringInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${stringObjs_UI_DIR})

add_subdirectory(StringPref)
