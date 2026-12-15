# Mine Sweeper (mine.app) in C, beside the asm: one .goc per asm file
# (mine.goc for mine.asm, input.goc, output.goc, vgabmp.goc and
# monobmp.goc).  mine32.gp has the parameters; the 16-bit build keeps
# msweep.gp.  mineInt.goh has the classes of mine.asm.  The tiles of
# vgabmp.goc and monobmp.goc are made from the asm's by
# Port32/tools/asmbitmaps.awk.  Port32/ABI.md 13cs.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (mine.ui and the monikers of Art/), uic -g.
geos_uic(mineObjs ${cd}/mine.ui
         PROLOG ${cd}/mineUIClasses.goh
         INCLUDES ${cd} ${cd}/Art)

geos_geode(msweep TREE "WORLD/Games" GP mine32.gp REV mine.rev
           GOC ${cd}/mine.goc ${cd}/input.goc ${cd}/output.goc
               ${cd}/vgabmp.goc ${cd}/monobmp.goc
               ${mineObjs_UI_GOC}
           GOC_DEPENDS ${mineObjs_UI_GOH} ${cd}/mineInt.goh
                       ${cd}/mineUIClasses.goh
           INCLUDES ${cd} ${mineObjs_UI_DIR})
