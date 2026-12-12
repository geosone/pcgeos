# The screen saver "Melt" (melt.geo, SYSTEM/SAVERS) in C: melt.goc beside
# melt.asm, the application object of melt.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(meltObjs ${CMAKE_CURRENT_SOURCE_DIR}/melt.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/meltInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(melt TREE SYSTEM/SAVERS GP melt32.gp REV melt.rev
           GOC melt.goc ${meltObjs_UI_GOC}
           GOC_DEPENDS ${meltObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/meltInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${meltObjs_UI_DIR})

add_subdirectory(MeltPref)
