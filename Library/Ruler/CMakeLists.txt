# The ruler library (ruler.lib) in C, beside the asm: VisRulerClass,
# RulerContentClass, RulerViewClass and the scaling routines.
# ruler32.gp has the parameters; the 16-bit build keeps ruler.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ruler GP ruler32.gp
           GOC rulerManager.goc rulerC.goc rulerTables.goc rulerUtils.goc
               rulerDraw.goc rulerMethods.goc rulerContent.goc rulerView.goc
               rulerGrid.goc rulerGuide.goc rulerSelect.goc
               rulerConstrain.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
