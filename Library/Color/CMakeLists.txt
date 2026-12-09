# The color library (color.lib) in C, beside the asm: ColorSelectorClass
# and the gadgets of its other color dialog.
# color32.gp has the parameters; the 16-bit build keeps color.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the pictures (cvtpcx)
add_subdirectory(Art)
# The objects, monikers and strings of the selector (UI/uiManager.ui,
# uic -g).  The binary directory first: "Art/mkr*.ui" are then the
# pictures cvtpcx made (Art/CMakeLists.txt).
geos_uic(colorUI ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/colorInt.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEPENDS color_art)
geos_geode(color TREE SYSTEM GP color32.gp
           GOC UI/uiManager.goc UI/uiColor.goc UI/uiOtherColor.goc
               ${colorUI_UI_GOC}
           GOC_DEPENDS ${colorUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${colorUI_UI_DIR})
