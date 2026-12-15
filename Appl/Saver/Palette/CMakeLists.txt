# The screen saver "Palette" (palette.geo, SYSTEM/SAVERS) in C: palette.goc beside
# palette.asm, the application object of palette.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(paletteObjs ${CMAKE_CURRENT_SOURCE_DIR}/palette.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/paletteInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(palette TREE SYSTEM/SAVERS GP palette32.gp REV palette.rev
           GOC palette.goc ${paletteObjs_UI_GOC}
           GOC_DEPENDS ${paletteObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/paletteInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${paletteObjs_UI_DIR})

add_subdirectory(PalettePref)
