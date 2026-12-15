# Math Flash! (mflash.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(mflash TREE "WORLD/Extras" GP mflash.gp
           GOC MAPBOARD.goc MATHFLSH.goc PASSWORD.goc SOUND.goc STUD_DB.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_mflash geode_treplib)
