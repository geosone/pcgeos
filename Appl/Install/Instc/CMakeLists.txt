# Install Creator (ICreat.app, RABE-Soft), the program that makes an
# installer, in goc only: one geode of all its .goc files (the 16-bit build
# has local.mk for it).  instc32.gp has the parameters; the 16-bit
# parameters stay in instc.gp.  Port32/ABI.md 13ho.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(icreat TREE WORLD GP instc32.gp REV instc.rev
           GOC main/instc.goc main/instc2.goc main/iconedi.goc main/list.goc
               main/list2.goc main/tools.goc ui/appui.goc
               ftool/ftool.goc ftool/ftoolui.goc ftool/seldofc.goc
               inif/inif.goc inif/inifui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
