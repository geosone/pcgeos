# DOS launcher (launcher.app) in C, beside the asm: launcher.goc for
# launcher.asm, the UI and the strings of the resources by uic -g
# (launcher.ui).  launcher32.gp has the parameters (the code resource of
# launcher.gp has no entry: the C code is the module's); the 16-bit
# build keeps launcher.gp.  Port32/ABI.md 13hk.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(launcherObjs ${cd}/launcher.ui
         PROLOG ${cd}/launcherClass.goh
         CHUNKS launcherFlags launcherDocReaderToken
         INCLUDES ${cd} ${cd}/Art ${PROJECT_SOURCE_DIR}/Include)

geos_geode(launcher TREE WORLD GP launcher32.gp REV launcher.rev
           GOC ${cd}/launcher.goc ${launcherObjs_UI_GOC}
           GOC_DEPENDS ${launcherObjs_UI_GOH} ${cd}/launcherClass.goh
           INCLUDES ${cd} ${launcherObjs_UI_DIR})
