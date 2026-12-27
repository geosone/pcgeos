# The Graphical Setup of the Bullet (bstartup.app), in C beside the asm:
# one .goc per asm file (bstartup.goc for bstartup.asm, bsProcess.goc,
# bsPrimary.goc, bsWelcome.goc, bsTimeDate.goc, bsCalibrate.goc).
# bstartup32.gp has the parameters; the 16-bit build keeps bstartup.gp.
# bstartupInt.goh has the classes of bstartup.def.  It goes to
# SYSTEM/SYSAPPL, where the UI looks for the startup application of
# "[system] continueSetup".  Port32/ABI.md 13hl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (bstartup.ui), uic -g.  The prolog declares the classes
# (bstartupInt.goh).  The uic target is bstartupObjs, not to clash with
# bstartup.goc.
geos_uic(bstartupObjs ${CMAKE_CURRENT_SOURCE_DIR}/bstartup.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/bstartupInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(bstartup TREE SYSTEM/SYSAPPL GP bstartup32.gp
           GOC bstartup.goc bsProcess.goc bsPrimary.goc bsWelcome.goc
               bsTimeDate.goc bsCalibrate.goc
               ${bstartupObjs_UI_GOC}
           GOC_DEPENDS ${bstartupObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/bstartupInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${bstartupObjs_UI_DIR})
