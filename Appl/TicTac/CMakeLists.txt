# Tic Tac Toe (tictac.app): plain goc, no asm, no .ui (goc -cg of tictac.gp as it is).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(tictac TREE "WORLD/Games" GP tictac.gp GOC tictac.goc
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
