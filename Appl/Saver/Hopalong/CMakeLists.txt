# The screen saver "Hopalong" (hopalong.geo, SYSTEM/SAVERS) in C: hopalong.goc beside
# hopalong.asm, the application object of hopalong.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(hopalongObjs ${CMAKE_CURRENT_SOURCE_DIR}/hopalong.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/hopalongInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(hopalong TREE SYSTEM/SAVERS GP hopalong32.gp REV hopalong.rev
           GOC hopalong.goc ${hopalongObjs_UI_GOC}
           GOC_DEPENDS ${hopalongObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/hopalongInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${hopalongObjs_UI_DIR})

add_subdirectory(HopalongPref)
