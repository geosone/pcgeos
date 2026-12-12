# The screen saver "Bobbin" (bobbin.geo, SYSTEM/SAVERS) in C: bobbin.goc beside
# bobbin.asm, the application object of bobbin.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(bobbinObjs ${CMAKE_CURRENT_SOURCE_DIR}/bobbin.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bobbinInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(bobbin TREE SYSTEM/SAVERS GP bobbin32.gp REV bobbin.rev
           GOC bobbin.goc ${bobbinObjs_UI_GOC}
           GOC_DEPENDS ${bobbinObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bobbinInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bobbinObjs_UI_DIR})

add_subdirectory(BobbinPref)
