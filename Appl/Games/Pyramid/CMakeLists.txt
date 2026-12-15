# Pyramid (pyramid.app) in C, beside the asm: one .goc per asm file
# (pyramid.goc for pyramid.asm, pyramidGame.goc, pyramidDeck.goc).
# pyramid32.gp has the parameters; the 16-bit build keeps pyramid.gp.
# pyramidInt.goh has the classes of pyramid.def.  Port32/ABI.md 13cp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (pyramid.ui and the moniker of Art/), uic -g.
geos_uic(pyramidObjs ${cd}/pyramid.ui
         PROLOG ${cd}/pyramidUIClasses.goh
         INCLUDES ${cd} ${cd}/Art)

geos_geode(pyramid TREE "WORLD/Games" GP pyramid32.gp REV pyramid.rev
           GOC ${cd}/pyramid.goc ${cd}/pyramidGame.goc ${cd}/pyramidDeck.goc
               ${pyramidObjs_UI_GOC}
           GOC_DEPENDS ${pyramidObjs_UI_GOH} ${cd}/pyramidInt.goh
                       ${cd}/pyramidUIClasses.goh
           INCLUDES ${cd} ${pyramidObjs_UI_DIR})
