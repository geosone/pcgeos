# The screen saver "Noodle" (noodle.geo, SYSTEM/SAVERS) in C: noodle.goc beside
# noodle.asm, the application object of noodle.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(noodleObjs ${CMAKE_CURRENT_SOURCE_DIR}/noodle.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/noodleInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(noodle TREE SYSTEM/SAVERS GP noodle32.gp REV noodle.rev
           GOC noodle.goc ${noodleObjs_UI_GOC}
           GOC_DEPENDS ${noodleObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/noodleInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${noodleObjs_UI_DIR})

add_subdirectory(NoodlePref)
