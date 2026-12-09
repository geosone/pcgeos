# The ruler library (ruler.lib) in C, beside the asm: VisRulerClass,
# RulerContentClass, RulerViewClass, the scaling routines and the
# ruler controllers.
# ruler32.gp has the parameters; the 16-bit build keeps ruler.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The objects and strings of the controllers (ruler.ui, uic -g).
geos_uic(rulerUI ${CMAKE_CURRENT_SOURCE_DIR}/ruler.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/rulerUIClasses.goh
         RESOURCES ControlStrings RulerTypeControlUI GuideCreateControlUI
                   RulerGuideControlUI RulerGridControlUI RulerShowControlUI
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(ruler TREE SYSTEM GP ruler32.gp
           GOC rulerManager.goc rulerC.goc rulerTables.goc rulerUtils.goc
               rulerDraw.goc rulerMethods.goc rulerContent.goc rulerView.goc
               rulerGrid.goc rulerGuide.goc rulerSelect.goc
               rulerConstrain.goc uiControlCommon.goc uiRulerTypeControl.goc
               uiGuideCreateControl.goc uiGridSpacingControl.goc
               uiRulerShow.goc uiRulerGuideControl.goc ${rulerUI_UI_GOC}
           GOC_DEPENDS ${rulerUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${rulerUI_UI_DIR})
