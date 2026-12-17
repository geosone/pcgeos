# The HTTP cookie library (cookies.lib, Breadbox): C of the 16-bit build.
# SSL_ENABLE and COOKIE_ENABLE as in local.mk (a secure cookie goes to a
# secure connection only; the flags are the library's own, it does not use
# the ssl library).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(cookies TREE SYSTEM GP cookies32.gp GOC Cookies.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           DEFINITIONS SSL_ENABLE COOKIE_ENABLE
           GOC_DEFINES SSL_ENABLE COOKIE_ENABLE
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_cookies geode_netutils)
