# The text library (text.geo) in C, beside the asm: VisTextClass with
# the text of small objects (TextStorage/), the single character and
# paragraph attribute (TextAttr/), the lines (TextLine/), the selection
# with cursor, keys and mouse (TextSelect/), the clipboard (TextTrans/),
# undo (TextUndo/), ink and handwriting (TextPen/), the controllers (UI/),
# the text ruler (Ruler/) so far.
# text32.gp has the parameters; the 16-bit build keeps text.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the pictures (cvtpcx)
add_subdirectory(Art)
add_subdirectory(Text)
add_subdirectory(TextStorage)
add_subdirectory(TextAttr)
add_subdirectory(TextLine)
add_subdirectory(TextRegion)
add_subdirectory(TextSearchSp)
add_subdirectory(TextSelect)
add_subdirectory(TextTrans)
add_subdirectory(TextUndo)
add_subdirectory(TextGraphic)
add_subdirectory(TextPen)
add_subdirectory(Ruler)
add_subdirectory(UI)
geos_get_sources(_text_goc text_goc)
# The objects of the controllers' UI (UI/uiManager.ui, uic -g): those of
# the controllers in C so far.  The binary directory first: "Art/mkr*.ui"
# are then the pictures cvtpcx made (Art/CMakeLists.txt).  The GPC
# definitions are local.mk's (textInt.goh has them for the C code).
geos_uic(textUI ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManagerUI.goh
         RESOURCES TextStyleSheetControlUI TextStyleControlUI
                   TextStyleControlToolboxUI FontAttrControlUI
                   JustificationControlUI JustificationControlToolboxUI
                   ParaSpacingControlUI LineSpacingControlUI
                   LineSpacingControlToolboxUI DefaultTabsControlUI
                   MarginControlUI ParaAttrControlUI DropCapControlUI
                   HyphenationControlUI HyphenationControlToolboxUI
                   PointSizeControlUI PointSizeControlToolboxUI
                   FontControlUI FontControlToolboxUI
                   BorderControlUI TextCountControlUI TabControlUI
                   TextRulerControlUI TextHelpControlUI
                   SearchReplaceControlUI SearchReplaceControlToolboxUI
                   AppTCMonikerResource AppTMMonikerResource
                   AppTCGAMonikerResource ControlStrings
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GPC_TEXT_STYLE GPC_SPELL GPC_ART GPC_DOS_LONG_NAME
         DEPENDS text_art
         # (uiBorder.ui gives the sides' boolean group an item group's
         # status message: esp made it BGROUP_UNUSED, never sent)
         # (uiSearchReplace.ui gives its fields a minimum line height of
         # the text object: goc takes no VisText vardata on a GenText,
         # uiSearchReplace.goc adds it to the duplicated fields)
         OMIT_VARDATA GenBooleanGroup:ATTR_GEN_ITEM_GROUP_STATUS_MSG
                      NoGraphicsText:ATTR_VIS_TEXT_MINIMUM_SINGLE_LINE_HEIGHT)
# The bitmaps and pointer images of the text ruler (Ruler/rulerManager.ui).
geos_uic(textRulerUI ${CMAKE_CURRENT_SOURCE_DIR}/Ruler/rulerManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/Ruler/rulerManagerUI.goh
         RESOURCES RulerBitmapUI
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Ruler)
geos_geode(text TREE SYSTEM GP text32.gp GOC ${_text_goc} ${textUI_UI_GOC}
               ${textRulerUI_UI_GOC}
           GOC_DEPENDS ${textUI_UI_GOH} ${textRulerUI_UI_GOH}
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/UI
                    ${CMAKE_CURRENT_SOURCE_DIR}/Ruler
                    ${textUI_UI_DIR} ${textRulerUI_UI_DIR})
