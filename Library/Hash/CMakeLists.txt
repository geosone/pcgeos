# The hash library (hash.lib) in C, beside the asm: one C file for each asm
# file (hC, hHeap, hHeapEC, hIndex, hIndexEC, hMain, manager as
# hashManager); hashInt.goh has what they share.  hash32.gp has the
# parameters; the 16-bit build keeps hash.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(hs ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(hash TREE SYSTEM GP hash32.gp REV hash.rev
           GOC ${hs}/hC.goc ${hs}/hHeap.goc ${hs}/hHeapEC.goc
               ${hs}/hIndex.goc ${hs}/hIndexEC.goc ${hs}/hMain.goc
               ${hs}/hashManager.goc
           GOC_DEPENDS ${hs}/hashInt.goh ${PROJECT_SOURCE_DIR}/CInclude/hash.h
           INCLUDES ${hs}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
