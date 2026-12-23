# GrafCalc (grafcalc.app, W. Konczynski): the graphing calculator, its .goc
# files built as they are for 32 bits (BreadboxApps.cmake).  Port32/ABI.md
# 13ff.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
include(${PROJECT_SOURCE_DIR}/Appl/Breadbox/BreadboxApps.cmake)
set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_bb_app(grafcalc
  GOC Main/bereich.goc Main/calcvalue.goc Main/edit.goc Main/funktion.goc
      Main/grprop.goc Main/keyboard.goc Main/options.goc Main/parser.goc
      Main/process.goc Main/sprachenwahl.goc Main/view.goc UI/appui.goc
  INCLUDES ${cd}/Main ${cd}/UI)
