# CAddress Book (cdex.app, Breadbox), a GeoDex in goc only: one geode of
# all its .goc files (the 16-bit build has no Makefile for it).  cdex32.gp
# has the parameters; the 16-bit parameters stay in cdex.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cdex TREE WORLD GP cdex32.gp REV cdex.rev
           GOC DB/Display.goc DB/Record.goc DB/Update.goc DB/dbUtils.goc
               Dial/Phone.goc Dial/dUtils.goc File/Document.goc
               Impex/Export.goc Impex/Import.goc
               Main/Edit.goc Main/Exit.goc Main/GeoDex.goc Main/Init.goc
               Main/mUtils.goc
               Misc/LtrTbInv.goc Misc/Ltrs.goc Misc/LtrsDrw.goc
               Misc/Search.goc Misc/View.goc UI/Strings.goc UI/uiMain.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
