# Poker (gwpoker.app) in C, beside the asm: one .goc per asm file
# (gwpoker.goc for gwpoker.asm, pokerGame.goc, payoffDisplay.goc and
# pokerSound.goc).  gwpoker32.gp has the parameters; the 16-bit build
# keeps gwpoker.gp.  gwpokerInt.goh has the classes and the constants of
# the asm's class definitions, myMacros.def and sizes.def.
# Port32/ABI.md 13er.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (gwpoker.ui and the monikers of Art/), uic -g.
geos_uic(gwpokerObjs ${cd}/gwpoker.ui
         PROLOG ${cd}/gwpokerUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${cd}/../../Art)

geos_geode(gwpoker TREE "WORLD/Games" GP gwpoker32.gp REV gwpoker.rev
           GOC ${cd}/gwpoker.goc ${cd}/pokerGame.goc
               ${cd}/payoffDisplay.goc ${cd}/pokerSound.goc
               ${gwpokerObjs_UI_GOC}
           GOC_DEPENDS ${gwpokerObjs_UI_GOH} ${cd}/gwpokerInt.goh
                       ${cd}/gwpokerUIClasses.goh
           INCLUDES ${cd} ${gwpokerObjs_UI_DIR})
