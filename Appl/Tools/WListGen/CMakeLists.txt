# Word List Creator (wlgen.app), the tool that builds the word list of the
# Word Matcher.  Plain goc of the 16-bit build (no asm).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(wlgen TREE "WORLD/Extras" GP wlistgen.gp
           GOC wlistgen.goc appui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_wlgen geode_wmlib)
