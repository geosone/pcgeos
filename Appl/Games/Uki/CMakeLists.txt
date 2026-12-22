# Uki (uki.app) in C, beside the asm: one .goc per asm file (uki.goc for
# uki.asm, ukiCommon.goc, ukiMouse.goc and ukiKbd.goc).  uki32.gp has the
# parameters; the 16-bit build keeps uki.gp.  ukiInt.goh has the classes
# and the constants of uki.def and ukiCommon.def.  Port32/ABI.md 13es.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
# The UI (uki.ui and the monikers of Art/), uic -g.
geos_uic(ukiObjs ${cd}/uki.ui
         PROLOG ${cd}/ukiUIClasses.goh
         INCLUDES ${cd} ${cd}/Art
         DEFINITIONS UKI_PORT32=1)

geos_geode(uki TREE "WORLD/Games" GP uki32.gp REV uki.rev
           GOC ${cd}/uki.goc ${cd}/ukiCommon.goc ${cd}/ukiMouse.goc
               ${cd}/ukiKbd.goc ${ukiObjs_UI_GOC}
           GOC_DEPENDS ${ukiObjs_UI_GOH} ${cd}/ukiInt.goh
                       ${cd}/ukiUIClasses.goh
           INCLUDES ${cd} ${ukiObjs_UI_DIR})
