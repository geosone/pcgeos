# GeoFile (geofile.app), the flat file database application, in C beside
# the asm: its .goc files as they are (the UI is goc objects, no .ui),
# DocAsm/docButtn.goc after docButtn.asm (TitledGenItemClass's
# TitledGenItemSpecBuild); docasmManager.asm only includes it.
# geofile32.gp has the parameters; the 16-bit build keeps geofile.gp.
# Port32/ABI.md 13fk.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_gf_goc DocAsm/docasmManager.goc DocAsm/docButtn.goc
    Document/docGroup.goc Document/document.goc Localize/strings.goc
    Main/mAppl.goc Main/mFldOrdr.goc Main/mFldOrgz.goc Main/mLayouts.goc
    Main/mModes.goc Main/mProcess.goc Main/mSorting.goc Main/mSubsets.goc
    UI/uiLayout.goc UI/uiMain.goc UI/uiMarked.goc UI/uiModify.goc
    UI/uiTmplat.goc)

geos_geode(geofile TREE WORLD GP geofile32.gp REV geofile.rev
           GOC ${_gf_goc}
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/geofile.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/gfButton.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/Art
                    ${PROJECT_SOURCE_DIR}/Library/FlatFile)
geos_geode_depends(geofile geode_ffile)
