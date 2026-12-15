# The C Interface Gadgets library (cgadget.geo): the repeat trigger, the
# date and time input gadgets.  goc of the 16-bit build; cgadget32.gp has
# the parameters, the 16-bit build keeps cgadget.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cgadget TREE SYSTEM GP cgadget32.gp
           GOC DateInp.goc RptTrig.goc TimeInp.goc uiDI.goc uiTI.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
                    ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
