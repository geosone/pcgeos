# Arabic Writer (arabicwp.app, Breadbox): a fork of GeoWrite (48 asm files,
# 41 identical to Appl/GeoWrite) on Port32.  The code is GeoWrite's C
# (Appl/GeoWrite, compiled with ARABIC_WP) and the UI is this directory's
# own (UI/uiManager.ui and Document/documentManager.ui with the Arabic
# changes: the About dialog, no spell and thesaurus controls, the Arabic
# search/replace controller (Include/arabtool.uih), 18 point text,
# right-to-left article text, the ini category "arabicwp", the names).
# The differences of the code are the #ifdef ARABIC_WP in GeoWrite's
# Main/mainAppUI.goc (ini category "awp", no thesaurus or spell controls),
# Document/documentMasterPage.goc (the master page text right-to-left),
# Document/documentData.goc (the 18 point text style) and writeInt.goh
# (the font 0x1FCC).  Not ported (as in GeoWrite): Main/mainAbbrev.asm and
# the batch RTF code of UI/uiSuperIC.asm (their switches are off).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
if(NOT TARGET geode_arabtool OR NOT GEOWRITE_GOC)
  return()
endif()

set(_gw ${PROJECT_SOURCE_DIR}/Appl/GeoWrite)
set(_arab_uic_defs INDEX_NUMBERS ENABLE_CALC_MARGINS_KEY)
# (the targets' names are the generated files' names, writeObjs.goh and
# writeDocObjs.goh, which GeoWrite's C files include)
geos_uic(writeObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/arabUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}
                  ${_gw}
         DEFINITIONS ${_arab_uic_defs})
geos_uic(writeDocObjs ${CMAKE_CURRENT_SOURCE_DIR}/Document/documentManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/arabUIClasses.goh
         RESOURCES StringsUI BodyRulerTempUI ArticleTempUI MasterPageTempUI
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}
                  ${_gw}
         DEFINITIONS ${_arab_uic_defs}
         HEADERS "MasterPageTempUI:MasterPageBlockHeader=0, 0, 0, {0}")

geos_geode(arabicwp TREE WORLD GP arabicwp32.gp REV geowrite.rev
           GOC ${GEOWRITE_GOC} ${writeObjs_UI_GOC} ${writeDocObjs_UI_GOC}
           GOC_DEPENDS ${writeObjs_UI_GOH} ${writeDocObjs_UI_GOH}
                       ${_gw}/writeInt.goh ${_gw}/writeProto.goh
                       ${_gw}/writeUIClasses.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/arabUIClasses.goh
           DEFINITIONS ARABIC_WP
           GOC_DEFINES ARABIC_WP
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${_gw} ${writeObjs_UI_DIR})
add_dependencies(geode_arabicwp geode_arabtool)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(
    ${CMAKE_CURRENT_BINARY_DIR}/goc/arabicwp32/writeDocObjs.c
    PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
endif()
