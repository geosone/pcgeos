# Studio (bindery.app, "Bindery"), the desktop publishing program, in C
# beside the asm: one .goc per asm file that the module managers include
# (Article/articleManager.asm, Document/documentManager.asm,
# Main/mainManager.asm, UI/uiManager.asm).  Studio is the sibling of
# GeoWrite (Appl/GeoWrite), whose C files these were made from, the asm
# of Studio read against the asm of GeoWrite.  Each module's manager
# (<module>Manager.goc) has the @classdecl lines of its classes and the
# @extern method lines of the module's files.  UI/uiRowColumn.asm and
# UI/uiFixed.asm have no C when they are not in Studio's uiManager.asm
# (the asm's own switches).  bindery32.gp has the parameters; the 16-bit
# build keeps bindery.gp.  Port32/ABI.md 13hm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})

# The UI (UI/uiManager.ui and the files it includes, the monikers) and
# the document's strings and object templates (Document/documentManager.ui),
# uic -g.  The prolog declares Studio's classes and constants
# (studioInt.goh).  The uic targets are studioObjs and studioDocObjs, not
# to clash with a ported file name.  documentManager.ui: only StringsUI and
# the object templates; the data templates (documentData.ui) are element
# arrays uic -g cannot write: documentData.goc has them in C.
geos_uic(studioObjs ${cd}/UI/uiManager.ui
         PROLOG ${cd}/studioUIClasses.goh
         INCLUDES ${cd}/UI ${cd}/Document ${cd}
         DEFINITIONS ${_studio_uic_defs})
geos_uic(studioDocObjs ${cd}/Document/documentManager.ui
         PROLOG ${cd}/studioUIClasses.goh
         RESOURCES StringsUI BodyRulerTempUI ArticleTempUI MasterPageTempUI
         INCLUDES ${cd}/Document ${cd}/UI ${cd}
         DEFINITIONS ${_studio_uic_defs}
         HEADERS "MasterPageTempUI:MasterPageBlockHeader=0, 0, 0, {0}")

# The ported .goc files, one per asm file (a file is added here when its asm
# is ported and reviewed).  Work in progress: Article/articleArticle and
# Main/main{Process,App,AppUI} and most of Document/ are still to do.
set(_studio_goc)
foreach(f Article/articleManager
          Document/documentManager Document/documentAttrMgr
          Document/documentBody Document/documentData Document/documentDisplay
          Document/documentDraw Document/documentFlow Document/documentFrame
          Document/documentHdrFtr Document/documentHead Document/documentMerge
          Document/documentMergeScrap Document/documentRegion
          Document/documentUserSection Document/documentArticle
          Document/documentConvert Document/documentDocument
          Document/documentImpex Document/documentManip
          Document/documentMasterPage Document/documentMisc
          Document/documentNotify Document/documentPage
          Document/documentScroll Document/documentSearchSp
          Document/documentSection Document/documentUtils
          Document/documentOpenClose Document/documentVariable
          Document/documentContent
          Document/documentPrint
          Document/documentPageSetup
          Document/documentHelp
          Main/mainApp
          Main/mainAppUI
          Main/mainProcess
          Main/mainManager UI/uiManager UI/uiPageName)
  list(APPEND _studio_goc ${cd}/${f}.goc)
endforeach()

geos_geode(bindery TREE WORLD GP bindery32.gp REV bindery.rev
           GOC ${_studio_goc} ${studioObjs_UI_GOC} ${studioDocObjs_UI_GOC}
           GOC_DEPENDS ${studioObjs_UI_GOH} ${studioDocObjs_UI_GOH}
                       ${cd}/studioInt.goh ${cd}/studioProto.goh
                       ${cd}/studioUIClasses.goh
           INCLUDES ${cd} ${studioObjs_UI_DIR})
