# GeoWrite, the word processor (write.app), in C beside the asm: one .goc
# per asm file that the module managers include in this build
# (local.mk's INDEX_NUMBERS and ENABLE_CALC_MARGINS_KEY).  Each module's
# manager (<module>Manager.goc) has the @classdecl lines of its classes
# and the @extern method lines of the module's files.  No C file for
# Main/mainAbbrev.asm (_ABBREVIATED_PHRASE), UI/uiPrint.asm (_DWP),
# UI/uiFixed.asm and UI/uiRowColumn.asm (PZ_PCGEOS) and UI/uiSuperIC.asm
# (all of it _BATCH_RTF): their managers include them only under those
# switches, which are off.  write32.gp has the parameters; the 16-bit
# build keeps write.gp.  Port32/ABI.md 13bt (GeoDraw, the model).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (UI/uiManager.ui and the files it includes, the monikers) and
# the document's strings and object templates (Document/documentManager.ui),
# uic -g with the defines of local.mk.  The prolog declares GeoWrite's
# classes and constants (writeInt.goh).  The uic targets are writeObjs and
# writeDocObjs, not to clash with a ported file name.
# documentManager.ui: only StringsUI and the object templates.  Its data
# templates (documentData.ui: CharAttrElementTemp ... NameElementTemp)
# are element arrays uic -g cannot write (Esp macros with label
# arithmetic and conditionals in the data); documentData.goc has them in
# C with the templates of documentData.asm.  MasterPageTempUI's block
# header is MasterPageBlockHeader (documentManager.asm wrote its fields
# after uic's header by hand).  BodyRulerTempUI's header word
# GOBBH_mainGrObjBlock of the asm is read by nothing and left out.
set(_write_uic_defs INDEX_NUMBERS ENABLE_CALC_MARGINS_KEY)
geos_uic(writeObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/writeUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS ${_write_uic_defs})
geos_uic(writeDocObjs ${CMAKE_CURRENT_SOURCE_DIR}/Document/documentManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/writeUIClasses.goh
         RESOURCES StringsUI BodyRulerTempUI ArticleTempUI MasterPageTempUI
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS ${_write_uic_defs}
         HEADERS "MasterPageTempUI:MasterPageBlockHeader=0, 0, 0, {0}")

set(_write_goc Article/articleManager.goc Article/articleArticle.goc)
foreach(f Manager Data Document OpenClose Content Article Section Page Draw
          Manip Utils Flow Frame Notify Misc Print Merge MergeScrap Head
          AttrMgr Body HdrFtr UserSection PageSetup Region MasterPage
          Display Scroll Impex Variable Convert Help SearchSp)
  list(APPEND _write_goc Document/document${f}.goc)
endforeach()
foreach(f Manager Process App AppUI)
  list(APPEND _write_goc Main/main${f}.goc)
endforeach()
foreach(f Manager WriteDC Template GifImage)
  list(APPEND _write_goc UI/ui${f}.goc)
endforeach()

# for ArabicWP (Appl/Breadbox/ArabicWP), a build of the same sources with
# ARABIC_WP: the list of the C files, with their paths
set(_wg)
foreach(f IN LISTS _write_goc)
  list(APPEND _wg ${CMAKE_CURRENT_SOURCE_DIR}/${f})
endforeach()
set(GEOWRITE_GOC ${_wg} CACHE INTERNAL "GeoWrite C files")

geos_geode(write TREE WORLD GP write32.gp REV geowrite.rev
           GOC ${_write_goc} ${writeObjs_UI_GOC} ${writeDocObjs_UI_GOC}
           GOC_DEPENDS ${writeObjs_UI_GOH} ${writeDocObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/writeInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/writeProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/writeUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${writeObjs_UI_DIR})
# MainBody's and MasterPageBody's ATTR_GB_ACTION_NOTIFICATION
# (documentData.ui) is grobj.def's GrObjActionNotificationStruct, a count
# and an optr; grobj.goh's has a third field, GOANS_message, which nothing
# reads.  uic writes the two values of the .ui file.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(
    ${CMAKE_CURRENT_BINARY_DIR}/goc/write32/writeDocObjs.c
    PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
endif()
