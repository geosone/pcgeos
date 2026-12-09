# The spline library (spline.lib) in C, beside the asm: VisSplineClass
# (Spline/, one .goc per asm file), Blend (Blend/) and the spline
# controllers (UI/).  spline32.gp has the parameters; the 16-bit build
# keeps spline.gp.  Port32/ABI.md 13bl.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the pictures of the markers (cvtpcx)
add_subdirectory(Art)
# The controllers' objects, the marker monikers and the strings
# (UI/uiMain.ui, uic -g, with -DGPC -DGPC_ONLY as local.mk;
# MARKER_STD_SIZE of splineConstant.def for the marker pictures).
geos_uic(splineObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiMain.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/splineUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GPC GPC_ONLY MARKER_STD_SIZE=12
         DEPENDS spline_art)

set(_spline_goc)
foreach(f Manager Attrs Controls CutPaste Data DragRect DragSelect Draw EC
          EndSelect Goto GState GString InsertDelete Marker Math Methods Mode
          Operate Ptr Scratch SplitJoin StartSelect Suspend Target UI
          Undo Utils VisBounds)
  list(APPEND _spline_goc Spline/spline${f}.goc)
endforeach()
list(APPEND _spline_goc Blend/blend.goc UI/uiManager.goc UI/uiControl.goc
     UI/uiMarker.goc UI/uiPoint.goc UI/uiPolyline.goc UI/uiSmoothness.goc
     UI/uiOpenClose.goc)
geos_geode(spline TREE SYSTEM GP spline32.gp
           GOC ${_spline_goc} ${splineObjs_UI_GOC}
           GOC_DEPENDS ${splineObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/splineInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/splineProto.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${splineObjs_UI_DIR})
