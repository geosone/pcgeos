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
# the find controller: its trigger, tool, search control template, strings
geos_uic(findUI ${cv}/FindControl/findcontrolManager.ui
         PROLOG ${cv}/conviewUIClasses.goh
         INCLUDES ${cv}/FindControl ${cv}
         RESOURCES ContentFindUI ContentFindToolUI
                   ContentFindSearchControlTemplate ContentFindStrings
                   ContentFindTCMonikeResource)
# the send controller: its menu, tool, dialog and print control templates
geos_uic(sendUI ${cv}/SendControl/sendcontrolManager.ui
         PROLOG ${cv}/conviewUIClasses.goh
         INCLUDES ${cv}/SendControl ${cv}
         RESOURCES ContentSendUI ContentSendToolUI ContentSendTemplate
                   ContentPrintTemplate ContentSendStrings
                   ContentSendTCMonikeResource)
# the navigation controller: its triggers, tools, history dialog, strings
geos_uic(navUI ${cv}/NavControl/navcontrolManager.ui
         PROLOG ${cv}/conviewUIClasses.goh
         INCLUDES ${cv}/NavControl ${cv}
         RESOURCES ContentNavUI ContentNavToolUI ContentNavTemplate
                   ContentNavStrings ContentNavTCMonikerResource)
geos_geode(conview TREE SYSTEM GP conview32.gp REV conview.rev
           GOC ${cv}/conviewManager.goc ${cv}/CtxtControl/ctxtcontrolControl.goc ${cv}/FindControl/findcontrolControl.goc ${cv}/SendControl/sendcontrolControl.goc ${cv}/NavControl/navcontrolControl.goc ${cv}/NavControl/navcontrolHistory.goc ${cv}/NavControl/navcontrolUtils.goc
               ${cv}/Main/mainName.goc ${cv}/Main/mainUtils.goc
               ${cv}/Main/mainFile.goc ${cv}/Main/mainBook.goc
               ${cv}/Main/mainNotify.goc ${cv}/Main/mainLink.goc
               ${cv}/Main/mainStartEnd.goc ${cv}/Main/mainText.goc
               ${cv}/Main/mainSpecialLink.goc ${cv}/Main/mainContentPointer.goc
               ${cv}/Main/mainCopy.goc ${cv}/Main/mainSearch.goc ${cv}/Main/mainHotspot.goc
               ${ctxtUI_UI_GOC} ${findUI_UI_GOC} ${sendUI_UI_GOC} ${navUI_UI_GOC} ${mainUI_UI_GOC}
           GOC_DEPENDS ${ctxtUI_UI_GOH} ${findUI_UI_GOH} ${sendUI_UI_GOH} ${navUI_UI_GOH} ${mainUI_UI_GOH} ${cv}/conviewInt.goh
                       ${cv}/conviewUIClasses.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/conview.goh
           INCLUDES ${cv} ${ctxtUI_UI_DIR} ${findUI_UI_DIR} ${sendUI_UI_DIR} ${navUI_UI_DIR} ${mainUI_UI_DIR})
