# Black Jack (bjack.app) in C, beside the asm: one .goc per asm file
# (bjack.goc for bjack.asm, bjackGame.goc for bjackGame.asm and
# bjackSound.goc for bjackSound.asm).  bjack32.gp has the parameters; the
# 16-bit build keeps bjack.gp.  bjackInt.goh has the classes and
# constants of the asm's class definitions, myMacros.def and sizes.def.
# Port32/ABI.md 13eq.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (bjack.ui and the monikers of Art/), uic -g.
geos_uic(bjackObjs ${cd}/bjack.ui
         PROLOG ${cd}/bjackUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${cd}/../../Art)

geos_geode(bjack TREE "WORLD/Games" GP bjack32.gp REV bjack.rev
           GOC ${cd}/bjack.goc ${cd}/bjackGame.goc ${cd}/bjackSound.goc
               ${bjackObjs_UI_GOC}
           GOC_DEPENDS ${bjackObjs_UI_GOH} ${cd}/bjackInt.goh
                       ${cd}/bjackUIClasses.goh
           INCLUDES ${cd} ${bjackObjs_UI_DIR})
