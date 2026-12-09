# The chart library (chart.lib) in C, beside the asm: the chart objects
# (ChartObjectClass and its subclasses, one object block per chart in the
# document), the ChartBody, the GrObj subclasses and the controllers, one
# .goc per asm file in the module directories.  Each module's manager
# (<module>Manager.goc) has the @classdecl lines of its classes.  No C
# files for the files the asm did not assemble (Main/, axisSpider.asm,
# seriesSpider.asm: SPIDER_CHART is PIZZA only; axisMisc.asm,
# axisTicks.asm, utilsTextObject.asm, titleMessages.asm), the empty ones
# (cobjectAttrs.asm, legendAttrs.asm, pareaRealize.asm, pareaEC.asm,
# seriesEC.asm, cbodySelect.asm) and utilsManager.asm (no classes).
# chart32.gp has the parameters; the 16-bit build keeps chart.gp.
# Port32/ABI.md 13bp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

# the type controller's monikers (cvtpcx)
add_subdirectory(Art)
# The chart template (ChartUI), the strings (StringUI), the controllers'
# objects and the tool monikers (UI/uiManager.ui, uic -g, with -DGPC
# -DGPC_ART as local.mk).  The prolog declares the chart classes of the
# template (chartInt.goh).  The uic target is chartObjs, not to clash
# with a ported file name.
geos_uic(chartObjs ${CMAKE_CURRENT_SOURCE_DIR}/UI/uiManager.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/chartUIClasses.goh
         INCLUDES ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}
                  ${CMAKE_CURRENT_SOURCE_DIR}/UI
         DEFINITIONS GPC GPC_ART
         DEPENDS chart_art)

set(_chart_goc)
foreach(f Manager Attrs Build Category EC Float Geometry GrObj Labels
          Position Range Realize Utils Value)
  list(APPEND _chart_goc Axis/axis${f}.goc)
endforeach()
foreach(f Manager Composite Create GrObj Notify Relocate Suspend Target
          Transfer UI)
  list(APPEND _chart_goc CBody/cbody${f}.goc)
endforeach()
foreach(f Manager Build Composite Geometry Position Realize State Utils)
  list(APPEND _chart_goc CComp/ccomp${f}.goc)
endforeach()
foreach(f Manager Rect Spline)
  list(APPEND _chart_goc CGrObj/cgrobj${f}.goc)
endforeach()
foreach(f Manager Attrs Build Data EC Geometry GrObj Order Position Realize
          Select State Utils)
  list(APPEND _chart_goc CGroup/cgroup${f}.goc)
endforeach()
foreach(f Manager Build Dual EC Event Geometry GrObj Multiple Notify
          Position Realize State Utils)
  list(APPEND _chart_goc CObject/cobject${f}.goc)
endforeach()
foreach(f Manager Build Geometry Item Pair Select)
  list(APPEND _chart_goc Legend/legend${f}.goc)
endforeach()
foreach(f Manager Build Geometry Position)
  list(APPEND _chart_goc PArea/parea${f}.goc)
endforeach()
foreach(f Manager Area Column Dual GroupRealize HighLow LegendRealize Line
          Pie Realize Scatter Utils)
  list(APPEND _chart_goc Series/series${f}.goc)
endforeach()
foreach(f Manager Build EC Find Geometry Relocate Select)
  list(APPEND _chart_goc SGroup/sgroup${f}.goc)
endforeach()
foreach(f Manager Build Geometry GrObj Realize)
  list(APPEND _chart_goc Title/title${f}.goc)
endforeach()
foreach(f Manager Axis Control Grid Group Type)
  list(APPEND _chart_goc UI/ui${f}.goc)
endforeach()
foreach(f EC File Float GrObj Group Object Strings Text UI)
  list(APPEND _chart_goc Utils/utils${f}.goc)
endforeach()

geos_geode(chart TREE SYSTEM GP chart32.gp REV chart.rev
           GOC ${_chart_goc} ${chartObjs_UI_GOC}
           GOC_DEPENDS ${chartObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/chartInt.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/chartProto.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/chartUIClasses.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${chartObjs_UI_DIR})
