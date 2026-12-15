# Teacher's Aide (taide.app, Breadbox): plain goc of the 16-bit build.
# The optr tables are filled at run time (Port32: an optr constant in an
# array initializer is not relocated).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(taide TREE "WORLD/Extras" GP taide.gp
           GOC att_mtds.goc DOC_MTDS.goc Exp_mtds.goc FNCTNS.goc gel_mtds.goc
               gri_mtds.goc gty_mtds.goc Imp_mtds.goc Lay_mtds.goc MOD_MTDS.goc
               rpt_mtds.goc SEATING.goc SET_MTDS.goc SNT_MTDS.goc STU_MTDS.goc
               TAIDE_UI.goc TXT_STRS.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_taide geode_basicdb geode_treplib geode_gridlib)
