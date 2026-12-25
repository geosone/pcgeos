# FreeCell (freecell.app) in C, beside the asm: one .goc per asm file
# (freecell.goc for freecell.asm, freecellGame.goc, freecellSound.goc).
# freecell32.gp has the parameters; the 16-bit build keeps freecell.gp.
# freecellInt.goh has the classes of freecell.def.  Port32/ABI.md 13fs.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (freecell.ui), uic -g.
geos_uic(freecellObjs ${cd}/freecell.ui
         PROLOG ${cd}/freecellUIClasses.goh
         INCLUDES ${cd})

geos_geode(freecell TREE "WORLD/Games" GP freecell32.gp
           GOC ${cd}/freecell.goc ${cd}/freecellGame.goc
               ${cd}/freecellSound.goc ${freecellObjs_UI_GOC}
           GOC_DEPENDS ${freecellObjs_UI_GOH} ${cd}/freecellInt.goh
                       ${cd}/freecellUIClasses.goh
           INCLUDES ${cd} ${freecellObjs_UI_DIR})
