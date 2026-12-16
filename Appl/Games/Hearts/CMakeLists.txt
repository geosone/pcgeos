# Hearts (hearts.app) in C, beside the asm: one .goc per asm file
# (hearts.goc for hearts.asm and heartsSound.asm, heartsGame.goc,
# heartsDeck.goc, heartsHand.goc).  hearts32.gp has the parameters; the
# 16-bit build keeps hearts.gp.  heartsInt.goh has the classes and
# constants of the asm's .def files.  Port32/ABI.md 13dd.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (hearts.ui and the moniker of Art/), uic -g.
geos_uic(heartsObjs ${cd}/hearts.ui
         PROLOG ${cd}/heartsUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${cd}/../../Art)

geos_geode(hearts TREE "WORLD/Games" GP hearts32.gp REV hearts.rev
           GOC ${cd}/hearts.goc ${cd}/heartsGame.goc
               ${cd}/heartsDeck.goc ${cd}/heartsHand.goc
               ${heartsObjs_UI_GOC}
           GOC_DEPENDS ${heartsObjs_UI_GOH} ${cd}/heartsInt.goh
                       ${cd}/heartsUIClasses.goh
           INCLUDES ${cd} ${heartsObjs_UI_DIR})
