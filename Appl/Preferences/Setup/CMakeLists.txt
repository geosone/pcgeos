# Graphical Setup (setup.app), in C beside the asm: one .goc per asm file
# setup.asm includes, with the two of ../Common it includes
# (commonUtils.goc, prefPrinter.goc).  The build is local.mk's.
# setup32.gp has the parameters; the 16-bit build keeps setup.gp.
# setupInt.goh has the classes of the .def files.  It goes to
# SYSTEM/SYSAPPL, where the UI starts it for "[system] continueSetup".
# Port32/ABI.md 13cq.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_common ${CMAKE_CURRENT_SOURCE_DIR}/../Common)

# The UI (setup.ui with its parts and the pictures of Art/), uic -g.  The
# uic target is setupObjs, not to clash with setup.goc.
geos_uic(setupObjs ${CMAKE_CURRENT_SOURCE_DIR}/setup.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/setupUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Art
                  ${_common}
         CHUNKS VideoRestartStyleElements MouseTestResultsParaAttrs
                PrinterTestResultsRulers PrinterSerialParaAttr)

geos_geode(setup TREE SYSTEM/SYSAPPL GP setup32.gp REV setup.rev
           GOC setup.goc setupUtils.goc setupScreenClass.goc
               setupPorts.goc setupProcess.goc setupVideo.goc
               setupMouse.goc setupPrinter.goc setupDispRes.goc
               setupSysInfo.goc setupSerialNum.goc setupUpgrade.goc
               setupUI.goc
               ${_common}/commonUtils.goc ${_common}/prefPrinter.goc
               ${setupObjs_UI_GOC}
           GOC_DEPENDS ${setupObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/setupInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/setupUIClasses.goh
                       ${_common}/commonInt.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_common}
                    ${setupObjs_UI_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
