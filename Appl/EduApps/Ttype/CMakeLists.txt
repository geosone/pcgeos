# Typing Tutor (ttype.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ttype TREE "WORLD/Extras" GP ttype.gp
           GOC ttdb.goc ttedit.goc ttkeyhan.goc ttkeyobj.goc ttresult.goc ttui.goc ttype.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_ttype geode_treplib)
