# The graphic object library (grobj.lib) in C, beside the asm: the body,
# the head, the attribute manager, GrObjClass and its shapes, pointers,
# vis guardians and wards, and the controllers, one .goc per asm file
# in the module directories.  Each module's manager (<module>Manager.goc)
# has the @classdecl lines of its classes.  No C files for the C stubs
# (bodyC.asm, grobjC.asm: the routines are the C routines), the class
# record files (bodyClass.asm, grobjClass.asm), the empty
# bodyCutCopyPaste.asm and the files the asm did not assemble
# (oldgroup.asm, bodyTest.asm, uiArrowheadControl.asm,
# uiEditSpecialControl.asm).  grobj32.gp has the parameters; the 16-bit
# build keeps grobj.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the tool and controller monikers (cvtpcx)
add_subdirectory(Art)
# The controllers' objects, the monikers, GrObjBitmapFormatDialogUI and
# GrObjControlUIStrings (UI/uiManager.ui, uic -g; local.mk's
# GPC_INSTRUCTIONS GPC_ART GPC_ONLY; uiGrObjConstant.def in the prolog).
# The Art/*.ui made by cvtpcx are in the binary directory, mkrLineAttr.ui
# and mkrTools.ui in the source.  The uic target is grobjObjs, not to
# clash with a ported file name.  OMIT_VARDATA: an item group's vardata
# the .ui gives a GenInteraction and a GenValue (esp's number meant
# something else there; goc takes none of another class).
geos_uic(grobjObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/grobjUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GPC_INSTRUCTIONS GPC_ART GPC_ONLY
         DEPENDS grobj_art
         OMIT_VARDATA GenInteraction:HINT_ITEM_GROUP_TOOLBOX_STYLE
                      GenValue:ATTR_GEN_ITEM_GROUP_STATUS_MSG)

set(_grobj_goc)
foreach(f Manager Arrays "" Utils Mgr Style StyleDesc StyleStrings StyleMerge)
  list(APPEND _grobj_goc Attr/attr${f}.goc)
endforeach()
foreach(f Manager ObjArray Mouse ProcessChildren Group Utils PriorityList ""
          Keyboard SelectionList SortableArray Align UI Attr Transfer Impex)
  list(APPEND _grobj_goc Body/body${f}.goc)
endforeach()
foreach(f Manager ErrorUtils AccessBody Other SelectionList Utils MathUtils
          TransformUtils HandleUtils "" Interactive Geometry UI Transfer Undo
          Draw Bounds Handles)
  list(APPEND _grobj_goc GrObj/grobj${f}.goc)
endforeach()
list(APPEND _grobj_goc GrObjVis/grobjvisManager.goc GrObjVis/grobjVis.goc
     GrObjVis/grobjBitmap.goc GrObjVis/grobjSpline.goc GrObjVis/grobjText.goc)
foreach(f guardianManager grobjVisGuardian grobjVisGuardianTransfer
          bitmapGuardian splineGuardian textGuardian multTextGuardian
          editTextGuardian)
  list(APPEND _grobj_goc Guardian/${f}.goc)
endforeach()
list(APPEND _grobj_goc Head/headManager.goc Head/head.goc)
foreach(f globalUtils largeRect strings globalErrorUtils)
  list(APPEND _grobj_goc Main/${f}.goc)
endforeach()
foreach(f Manager Utils "" Rotate Zoom)
  list(APPEND _grobj_goc Pointer/pointer${f}.goc)
endforeach()
foreach(f shapeManager rect roundedRect ellipse line group groupTransfer
          gstring arc)
  list(APPEND _grobj_goc Shape/${f}.goc)
endforeach()
foreach(f Manager ControlCommon CreateControl HideShowControl
          DraftModeControl CustomShapeControl CustomDuplicateControl
          AreaColorSelector BothColorSelector StartingGradientColorSelector
          EndingGradientColorSelector GradientFillControl
          BackgroundColorSelector InstructionControl ObscureAttrControl
          ArcControl NudgeControl MoveInsideControl GroupControl
          DefaultAttributesControl DuplicateControl PasteInsideControl
          ConvertControl LocksControl AlignControl AlignToGridControl
          RotateControl ScaleControl TransformControl SkewControl ToolControl
          BitmapToolControl HandleControl AreaAttrControl LineAttrControl
          LineColorSelector DepthControl FlipControl GrObjStyleSheetControl)
  list(APPEND _grobj_goc UI/ui${f}.goc)
endforeach()

geos_geode(grobj TREE SYSTEM GP grobj32.gp REV grobj.rev
           GOC ${_grobj_goc} ${grobjObjs_UI_GOC}
           GOC_DEPENDS ${grobjObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/grobjInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/grobjProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/grobjUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${grobjObjs_UI_DIR})
