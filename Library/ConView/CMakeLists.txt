# The book reader library (conview.geo) in C, beside the asm: the
# viewer's classes (Main), the controllers (CtxtControl, NavControl,
# FindControl, SendControl).  CInclude/conview.goh is the API;
# conview32.gp has the parameters, the 16-bit build keeps conview.gp.
# The pictures (Art) are the 16-bit build's, made by geos_art().
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cv ${CMAKE_CURRENT_SOURCE_DIR})
# the viewer's templates (the content, the book selector) and its strings
geos_uic(mainUI ${cv}/Main/mainManager.ui
         PROLOG ${cv}/conviewUIClasses.goh
         INCLUDES ${cv}/Main ${cv}
         DEFINITIONS CONVIEW_PORT32=1
         RESOURCES ContentTemplate BookFileSelectorTemplate ContentStrings
         CHUNKS ErrorArray)
# the context controller's tool and strings
geos_uic(ctxtUI ${cv}/CtxtControl/ctxtcontrolManager.ui
         PROLOG ${cv}/conviewUIClasses.goh
         INCLUDES ${cv}/CtxtControl ${cv}
         RESOURCES ContextToolUI ContextStrings)
geos_geode(conview TREE SYSTEM GP conview32.gp REV conview.rev
           GOC ${cv}/conviewManager.goc ${cv}/CtxtControl/ctxtcontrolControl.goc
               ${cv}/Main/mainName.goc ${cv}/Main/mainUtils.goc
               ${cv}/Main/mainFile.goc ${cv}/Main/mainBook.goc
               ${cv}/Main/mainNotify.goc ${cv}/Main/mainLink.goc
               ${ctxtUI_UI_GOC} ${mainUI_UI_GOC}
           GOC_DEPENDS ${ctxtUI_UI_GOH} ${mainUI_UI_GOH} ${cv}/conviewInt.goh
                       ${cv}/conviewUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/conview.goh
           INCLUDES ${cv} ${ctxtUI_UI_DIR} ${mainUI_UI_DIR})
