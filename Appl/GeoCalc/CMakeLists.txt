# GeoCalc, the spreadsheet application (geocalc.app), in C beside the
# asm: one .goc per asm file in Document/, Main/, Name/ and UI/.  Each
# module's manager (<module>Manager.goc) has the @classdecl lines of its
# classes.  No C files for the asm files this build does not assemble:
# Document/documentCtrl.asm (SUPER_IMPEX), Document/documentChart.asm,
# UI/uiTarget.asm and UI/uiNotifyGroup.asm (no code),
# UI/uiGeoCalcChartBody.asm and Impex/impex.asm ("if 0"),
# Main/mainDocument.asm, Main/mainHeader.asm, UI/uiList.asm and
# UI/uiFormat.asm (not included), Impex/impexManager.asm and
# Name/nameManager.asm (they include nothing else).  geocalc32.gp has
# the parameters; the 16-bit build keeps geocalc.gp.  Port32/ABI.md 13br.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The whole UI (UI/uiMain.ui and the files it includes, the monikers of
# Art/mkr*.ui), uic -g without GPC or SUPER_IMPEX as local.mk.  The prolog
# declares GeoCalc's classes and constants (geocalcInt.goh).  The uic
# target is geocalcObjs, not to clash with a ported file name.
# OMIT_VARDATA: the corner trigger's action data is a
# SpreadsheetRangeParams (the whole sheet), which C has no name of
# ATTR_GEN_TRIGGER_ACTION_DATA for; uiDisplay.goc adds it when the
# display is attached.
geos_uic(geocalcObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiMain.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/geocalcUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI ${CMAKE_CURRENT_SOURCE_DIR}
         OMIT_VARDATA CornerTrigger:ATTR_GEN_TRIGGER_ACTION_DATA)

set(_geocalc_goc)
foreach(f Manager Class New Graphic Mouse Setup Messages Manip Impex Head
          Split)
  list(APPEND _geocalc_goc Document/document${f}.goc)
endforeach()
foreach(f Manager Init Process)
  list(APPEND _geocalc_goc Main/main${f}.goc)
endforeach()
list(APPEND _geocalc_goc Name/nameUtils.goc)
foreach(f Manager Display GeoCalcApplication GeoCalcContent
          GeoCalcDisplayGroup GeoCalcEditBar GeoCalcSpreadsheet GeoCalcView)
  list(APPEND _geocalc_goc UI/ui${f}.goc)
endforeach()

geos_geode(geocalc TREE WORLD GP geocalc32.gp REV geocalc.rev
           GOC ${_geocalc_goc} ${geocalcObjs_UI_GOC}
           GOC_DEPENDS ${geocalcObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/geocalcInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/geocalcProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/geocalcUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${geocalcObjs_UI_DIR})
