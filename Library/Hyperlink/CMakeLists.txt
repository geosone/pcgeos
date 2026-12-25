# The hyperlink library (hyprlnk.geo) in C, beside the asm: the hyperlink
# controller (hyperlinkMain, hyperlinkUtils) and the page name controller
# (pageMain), one .goc per asm file.  CInclude/hyprlnk.goh is the API;
# hyprlnk32.gp has the parameters, the 16-bit build keeps hyprlnk.gp.
# The UI is the 16-bit build's .ui files.  Port32/ABI.md 13fr.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(hl ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(hyperlinkUI ${hl}/hyperlink.ui
         PROLOG ${hl}/hyperlinkUIClasses.goh
         INCLUDES ${hl} ${PROJECT_SOURCE_DIR}/Include
         RESOURCES HyperlinkControlUI HyperlinkControlStrings
                   PageNameControlToolUI PageNameControlUI Strings)
geos_geode(hyprlnk TREE SYSTEM GP hyprlnk32.gp
           GOC ${hl}/hyperlinkManager.goc
               ${hl}/hyperlinkMain.goc
               ${hl}/hyperlinkUtils.goc
               ${hl}/pageMain.goc
               ${hyperlinkUI_UI_GOC}
           GOC_DEPENDS ${hyperlinkUI_UI_GOH} ${hl}/hyperlinkInt.goh
                       ${hl}/hyperlinkUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/hyprlnk.goh
           INCLUDES ${hl} ${hyperlinkUI_UI_DIR})
geos_geode_depends(hyprlnk geode_text)
