# The site list database library (sitelist.lib, Breadbox): the site
# database and SiteSelectionClass, the C of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(sitelist TREE SYSTEM GP sitelist.gp GOC siteDB.goc siteui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
