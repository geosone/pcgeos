# Universal Installer (install.app, RABE-Soft), the installer program that
# Install Creator's output starts with, in goc only: one geode of all its
# .goc files.  instf32.gp has the parameters; the 16-bit parameters stay in
# instf.gp.  Port32/ABI.md 13ho.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(instf TREE WORLD GP instf32.gp REV instf.rev
           GOC Main/instf.goc Main/instf2.goc Main/iconedi.goc
               Main/dosicon.goc Main/tools.goc UI/appui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
