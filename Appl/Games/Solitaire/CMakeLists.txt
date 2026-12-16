# Solitaire (solitaire.app) in C, beside the asm: one .goc per asm file
# (solitaire.goc for solitaire.asm, solitaireGame.goc, solitaireHand.goc,
# solitaireTalon.goc).  solitaire32.gp has the parameters; the 16-bit
# build keeps soli.gp.  solitaireInt.goh has the classes of the asm's
# class declarations.  Port32/ABI.md 13da.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (solitaire.ui and the monikers of Art/; the quick tips of
# Appl/Art, as local.mk's UICFLAGS have it), uic -g.
geos_uic(solitaireObjs ${cd}/solitaire.ui
         PROLOG ${cd}/solitaireUIClasses.goh
         INCLUDES ${cd} ${cd}/Art ${cd}/../../Art)

geos_geode(solitaire TREE "WORLD/Games" GP solitaire32.gp REV solitaire.rev
           GOC ${cd}/solitaire.goc ${cd}/solitaireGame.goc
               ${cd}/solitaireHand.goc ${cd}/solitaireTalon.goc
               ${solitaireObjs_UI_GOC}
           GOC_DEPENDS ${solitaireObjs_UI_GOH} ${cd}/solitaireInt.goh
                       ${cd}/solitaireUIClasses.goh
           INCLUDES ${cd} ${solitaireObjs_UI_DIR})
