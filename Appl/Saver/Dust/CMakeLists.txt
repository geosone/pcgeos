# The screen saver "Dust" (dust.geo, SYSTEM/SAVERS) in C: dust.goc beside
# dust.asm, the application object of dust.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(dustObjs ${CMAKE_CURRENT_SOURCE_DIR}/dust.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/dustInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(dust TREE SYSTEM/SAVERS GP dust32.gp REV dust.rev
           GOC dust.goc ${dustObjs_UI_GOC}
           GOC_DEPENDS ${dustObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/dustInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${dustObjs_UI_DIR})

add_subdirectory(DustPref)
