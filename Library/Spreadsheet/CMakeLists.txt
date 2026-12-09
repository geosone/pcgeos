# The spreadsheet library (ssheet.lib) in C, beside the asm: the
# spreadsheet object (SpreadsheetClass), its rulers (SpreadsheetRulerClass)
# and the controllers, one .goc per asm file in Spreadsheet/, Ruler/ and
# UI/.  Each module's manager (<module>Manager.goc) has the @classdecl
# lines of its classes.  No C files for spreadsheetCutCopyDataChain.asm
# (not included by the manager), spreadsheetFormatDisplay.asm,
# spreadsheetFormatInit.asm and spreadsheetFormatMethods.asm (all
# "if 0").  ssheet32.gp has the parameters; the 16-bit build keeps
# ssheet.gp.  Port32/ABI.md 13bq.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the controllers' tool monikers (cvtpcx)
add_subdirectory(Art)
# The controllers' objects, ControlStrings, StringsUI and the tool
# monikers (UI/uiManager.ui, uic -g, with -DGPC -DGPC_ART -DGPC_ONLY as
# local.mk).  The prolog declares the library's own text classes
# (ssheetInt.goh).  The uic target is ssheetObjs, not to clash with a
# ported file name.
geos_uic(ssheetObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/ssheetUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GPC GPC_ART GPC_ONLY
         DEPENDS spreadsheet_art
         # (goc takes no VisText vardata on a GenText: the edit bar's
         # context notifications and the name texts' extended filter are
         # added by uiEditBar.goc and uiDefineName.goc.  The backspace
         # trigger's action data is six bytes of MSG_META_KBD_CHAR's three
         # words: uiEditBar.goc adds it as
         # ATTR_GEN_TRIGGER_ACTION_THREE_WORDS)
         OMIT_VARDATA
           EBCEditBar:ATTR_VIS_TEXT_SEND_CONTEXT_NOTIFICATIONS_EVEN_IF_NOT_FOCUSED
           SSDNText:ATTR_VIS_TEXT_EXTENDED_FILTER
           BackspaceButton:ATTR_GEN_TRIGGER_ACTION_DATA)

set(_ssheet_goc Spreadsheet/graphicsText.goc)
foreach(f Manager C Cell CellEdit Chart CutCopy CutCopyUtils Draw DrawUtils
          EditBar ErrorCheck ExprMethods Extent Fill Format FormulaCell
          Functions Geometry HeaderFooter Init Keyboard MethodFocus
          MethodMouse MethodMove MethodSelect MethodStyle NameCtrlInterface
          NameList NameMethods NameUtils Notes Notify Overlap Parse Paste
          PasteName PasteTransTbl Pointer Print QuickMoveCopy Range Recalc
          RowArray RowColumn Scroll Search Sort Space StyleToken TextScrap
          Utils Variable)
  list(APPEND _ssheet_goc Spreadsheet/spreadsheet${f}.goc)
endforeach()
foreach(f Manager Common Horiz Mouse Vert)
  list(APPEND _ssheet_goc Ruler/ruler${f}.goc)
endforeach()
foreach(f Manager Border BorderColor Chart ChooseFunction ChooseName
          DefineName Edit EditBar Fill Header Height Notes Options Recalc
          Sort Utils Width)
  list(APPEND _ssheet_goc UI/ui${f}.goc)
endforeach()

geos_geode(ssheet TREE SYSTEM GP ssheet32.gp REV spreadsheet.rev
           GOC ${_ssheet_goc} ${ssheetObjs_UI_GOC}
           GOC_DEPENDS ${ssheetObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/ssheetInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/ssheetProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/ssheetUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${ssheetObjs_UI_DIR})
