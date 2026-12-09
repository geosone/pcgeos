# GeoDraw, the drawing application (draw.app), in C beside the asm: one
# .goc per asm file in Document/, Main/ and UI/.  Each module's manager
# (<module>Manager.goc) has the @classdecl lines of its classes.  No C
# file for Document/BackupdocumentDocument.asm (documentManager.asm does
# not include it).  draw32.gp has the parameters; the 16-bit build keeps
# draw.gp.  Port32/ABI.md 13bt.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# The UI (UI/uiManager.ui and the files it includes, the monikers of
# Art/mkr*.ui) and the document's objects (Document/documentManager.ui),
# uic -g with BITMAP_EDITING as local.mk.  The prolog declares GeoDraw's
# classes and constants (drawInt.goh).  The uic targets are drawObjs and
# drawDocObjs, not to clash with a ported file name.
# OMIT_VARDATA: ExtAttrDialog (UI/uiMain.ui) is a GenInteraction with
# HINT_GEN_CONTROL_DESTROY_CHILDREN_WHEN_NOT_INTERACTABLE, a GenControl
# hint, which goc takes on no other class (no GenControl ever reads it
# there).
geos_uic(drawObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/drawUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS BITMAP_EDITING
         OMIT_VARDATA
           ExtAttrDialog:HINT_GEN_CONTROL_DESTROY_CHILDREN_WHEN_NOT_INTERACTABLE)
geos_uic(drawDocObjs ${CMAKE_CURRENT_SOURCE_DIR}/Document/documentManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/drawUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Document
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
                  ${CMAKE_CURRENT_SOURCE_DIR}
         DEFINITIONS BITMAP_EDITING)

set(_draw_goc)
foreach(f Manager Body Document Convert Utils Print Display ErrorCheck)
  list(APPEND _draw_goc Document/document${f}.goc)
endforeach()
foreach(f Manager Init)
  list(APPEND _draw_goc Main/main${f}.goc)
endforeach()
foreach(f Manager DrawApplication Main Template GifImage)
  list(APPEND _draw_goc UI/ui${f}.goc)
endforeach()

geos_geode(draw TREE WORLD GP draw32.gp REV geodraw.rev
           GOC ${_draw_goc} ${drawObjs_UI_GOC} ${drawDocObjs_UI_GOC}
           GOC_DEPENDS ${drawObjs_UI_GOH} ${drawDocObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/drawInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/drawProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/drawUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${drawObjs_UI_DIR})
