# ResEdit (resedit.app), the Localize directory, in C beside the asm: one
# .goc per asm file (Main/mainProcess.goc for Main/mainProcess.asm and so
# on).  localize32.gp has the parameters; the 16-bit build keeps
# localize.gp.  localizeInt.goh has the constants, structures and classes
# of the .def files.  The UI is UI/uiManager.ui (uic -g).
# Port32/ABI.md 13et.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(L ${CMAKE_CURRENT_SOURCE_DIR})
# OMIT_VARDATA: the batch directory selector (a file selector) has the item
# group hint HINT_ITEM_GROUP_SCROLLABLE in uiDocument.ui, which goc does not
# take on a GenFileSelector (the selector forwards no hints to its list).
geos_uic(localizeObjs ${L}/UI/uiManager.ui
         PROLOG ${L}/localizeUIClasses.goh
         OMIT_VARDATA ResEditBatchDirSelector:HINT_ITEM_GROUP_SCROLLABLE
         INCLUDES ${L} ${L}/UI ${L}/Art)

set(LOCALIZE_GOC
    Main/mainProcess.goc Main/mainList.goc Main/mainBatch.goc
    Text/textManager.goc Text/textDraw.goc
    Document/documentManager.goc
		Document/documentUtilities.goc Document/documentInitfile.goc Document/documentPath.goc Document/documentDB.goc Document/documentOpenClose.goc Document/documentResource.goc Document/documentParse.goc Document/documentDraw.goc
    Document/documentKeyboard.goc Document/documentList.goc
    Document/documentClipboard.goc Document/documentMisc.goc
    Document/documentMnemonic.goc Document/documentBuild.goc Document/documentCount.goc Document/documentSearch.goc Document/documentImpExp.goc Document/documentUpdate.goc Document/documentPatch.goc Document/documentPrint.goc
    Document/documentTransView.goc Document/documentSourceView.goc)
list(TRANSFORM LOCALIZE_GOC PREPEND ${L}/)

# the classes of the UI library by their 16-bit entry numbers (the objects of
# the geodes this tool reads relocate to them)
include(${L}/ui16entries.cmake)
generate_ui16_entries(${PROJECT_SOURCE_DIR}/Library/User/ui.gp
                      ${PROJECT_SOURCE_DIR}/Library/User/ui32.gp
                      ${CMAKE_CURRENT_BINARY_DIR}/ui16entries.h)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${PROJECT_SOURCE_DIR}/Library/User/ui.gp
             ${PROJECT_SOURCE_DIR}/Library/User/ui32.gp ${L}/ui16entries.cmake)

geos_geode(resedit TREE "WORLD/Extras" GP localize32.gp REV localize.rev
           GOC ${LOCALIZE_GOC} ${localizeObjs_UI_GOC}
           GOC_DEPENDS ${localizeObjs_UI_GOH} ${L}/localizeInt.goh
                       ${L}/localizeUIClasses.goh
           OPTIONS ${GEOS_OLD_GOC_OPTIONS}
           INCLUDES ${L} ${localizeObjs_UI_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal
                    ${CMAKE_CURRENT_BINARY_DIR})
