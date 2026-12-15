# Flash Card (flash.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(flash TREE "WORLD/Extras" GP flash.gp
           GOC app_mtds.goc edt_mtds.goc Flash_ui.goc password.goc txt_strs.goc vis_mtds.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
