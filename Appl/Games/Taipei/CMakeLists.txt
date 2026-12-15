# Taipei Mahjongg (taipei.app) in C, beside the asm: one .goc per asm
# file (taipeiManager.goc for taipeiManager.asm, taipei.goc,
# taipeiContent.goc, taipeiInit.goc and util.goc).  taipei32.gp has the
# parameters; the 16-bit build keeps tiles.gp.  taipeiInt.goh has the
# classes of taipei.def; taipeiBoard.goh the board of taipeiConfig.ui
# (Port32/tools/taipeiboard.awk).  Port32/ABI.md 13ct.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (taipei.ui, its config and the bitmaps), uic -g.  The board is
# C (taipeiBoard.goh): uic -C.
geos_uic(taipeiObjs ${cd}/taipei.ui
         PROLOG ${cd}/taipeiUIClasses.goh
         INCLUDES ${cd} ${cd}/Art
         CHUNKS BoardInfo)

geos_geode(taipei TREE "WORLD/Games" GP taipei32.gp REV taipei.rev
           GOC ${cd}/taipeiManager.goc ${cd}/taipei.goc
               ${cd}/taipeiContent.goc ${cd}/taipeiInit.goc ${cd}/util.goc
               ${taipeiObjs_UI_GOC}
           GOC_DEPENDS ${taipeiObjs_UI_GOH} ${cd}/taipeiInt.goh
                       ${cd}/taipeiUIClasses.goh ${cd}/taipeiBoard.goh
           INCLUDES ${cd} ${taipeiObjs_UI_DIR})
