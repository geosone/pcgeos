# The user interface library (ui.geo) in C, beside the asm: the visible
# classes (Vis/), GenClass and the generic tree (Gen/), the Flow
# utilities, FlowClass and the input map (User/) so far; each directory
# lists its files.  ui32.gp has the parameters; the 16-bit build keeps
# ui.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the pictures (cvtpcx)
add_subdirectory(Art)
add_subdirectory(Vis)
add_subdirectory(Gen)
add_subdirectory(Proc)
add_subdirectory(User)
add_subdirectory(UI)
add_subdirectory(IACP)
add_subdirectory(Token)
add_subdirectory(Help)
geos_get_sources(_ui_goc ui_goc)
# The objects of the controllers' .ui files (uic -g) of UI/uiManager.ui:
# of its resources those whose classes are in C so far.  The binary
# directory first: "Art/mkr*.ui" are then the pictures cvtpcx made of
# the PCX files (Art/CMakeLists.txt), not the ones checked in.
geos_uic(uiManager ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManagerUI.goh
         RESOURCES AppTCMonikerResource ControlStrings GenEditControlUI
                   GenEditControlToolboxUI GenPageControlUI
                   GenPageControlToolboxUI GenDisplayControlUI
                   GenDisplayControlToolboxUI GenViewControlUI
                   GenViewControlToolboxUI GenToolControlNormalUI
                   ExpressMenuControlUI AppSCMonikerResource
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
         DEPENDS user_art)
# The help controller's objects and strings (Help/helpControl.ui; the
# pointer image is in Help/helpPointerImage.goc).
geos_uic(helpUI ${CMAKE_CURRENT_SOURCE_DIR}/Help/helpControl.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/Help/helpControlUI.goh
         RESOURCES HelpControlUI HelpControlStrings
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Help)
geos_geode(ui TREE SYSTEM GP ui32.gp
           GOC ${_ui_goc} ${uiManager_UI_GOC} ${helpUI_UI_GOC}
           GOC_DEPENDS ${uiManager_UI_GOH} ${helpUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/UI
                    ${CMAKE_CURRENT_SOURCE_DIR}/Help ${uiManager_UI_DIR})
