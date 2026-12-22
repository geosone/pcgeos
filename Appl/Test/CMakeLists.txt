# The small test applications (DocUI, Talk, TestTextDir, WatcomCFloat),
# plain goc as they are (goc -cg of their .gp).  Port32/ABI.md 13em.
# KernelErrorTest (kerr, asm + .ui that forces kernel errors) and
# WebServ (webserv, asm) are not ported: see Port32/Port-Inventory.md.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(docui TREE "WORLD/Test" GP ${cd}/DocUI/docui.gp
           GOC ${cd}/DocUI/docui.goc OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode(talk TREE "WORLD/Test" GP ${cd}/Talk/talk.gp
           GOC ${cd}/Talk/talk.goc OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode(ttextdir TREE "WORLD/Test" GP ${cd}/TestTextDir/ttextdir.gp
           GOC ${cd}/TestTextDir/ttextdir.GOC OPTIONS ${GEOS_OLD_GOC_OPTIONS})
geos_geode(wccfloat TREE "WORLD/Test" GP ${cd}/WatcomCFloat/watcomcfloat.gp
           GOC ${cd}/WatcomCFloat/wccfloat.goc OPTIONS ${GEOS_OLD_GOC_OPTIONS})
