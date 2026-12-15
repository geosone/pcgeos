# FontMagick (FontMgck.app, Marcus Groeber), plain goc; the font driver of
# FONTDRVR/ is its own geode (fontdrvrManager.asm).  The gsol library
# marks the gstrings.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(fontmgck TREE "WORLD/Extras" GP fontmgck.gp
           FONTDRVR/fontdrvrManager.c
           GOC CHARSET/charset.goc DRAWFONT/drawfont.goc FONTM/fontm.goc
               NONLIN/nonlin.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/CHARSET
           OPTIONS ${GEOS_OLD_GOC_OPTIONS} -Wno-unused-variable)
add_dependencies(geode_fontmgck geode_gsol)
