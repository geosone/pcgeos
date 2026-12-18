# The URL drivers of the Breadbox browser (wmg3ext.lib, wmg3ftp.lib,
# wmg3http.lib), loaded by BbxBrow through the entries of htmldrv.h.
# PROTOCOL 7.0: the URL driver protocol the browser asks for
# (URL_DRV_PROTOMAJOR of htmldrv.h with PROGRESS_DISPLAY, product.h; the .rev files
# have 3.0).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_d ${CMAKE_CURRENT_SOURCE_DIR})
set(_urlopts ${GEOS_OLD_GOC_OPTIONS}
    -Wno-unknown-pragmas -Wno-sign-compare -Wno-empty-body
    -Wno-implicit-fallthrough -Wno-discarded-qualifiers
    -Wno-cast-function-type -Wno-address-of-packed-member)

geos_geode(wmg3ext TREE SYSTEM GP Wmg3Ext/wmg3ext32.gp
           GOC Wmg3Ext/wmg3ext.goc
           INCLUDES ${_d}/Wmg3Ext
           PROTOCOL 7.0
           OPTIONS ${_urlopts})
geos_geode(wmg3ftp TREE SYSTEM GP Wmg3Ftp/wmg3ftp32.gp
           GOC Wmg3Ftp/wmg3ftp.goc
           GOC_DEPENDS ${_d}/Wmg3Ftp/userpass.goh
           INCLUDES ${_d}/Wmg3Ftp
           PROTOCOL 7.0
           OPTIONS ${_urlopts})

# The HTTP driver: COOKIE_ENABLE and RECV_SPEED as in local.mk; SSL_ENABLE is
# off until the ssl library is ported (https URLs are refused)
geos_geode(wmg3http TREE SYSTEM GP Wmg3Http/wmg3http32.gp
           GOC Wmg3Http/WMG3HTTP.goc Wmg3Http/cookies.goc
               Wmg3Http/userpass.goc Wmg3Http/WMG3CON.goc
           GOC_DEPENDS ${_d}/Wmg3Http/wmg3http.goh ${_d}/Wmg3Http/wmg3con.goh
           INCLUDES ${_d}/Wmg3Http
           DEFINITIONS COOKIE_ENABLE RECV_SPEED
           GOC_DEFINES COOKIE_ENABLE RECV_SPEED
           PROTOCOL 7.0
           OPTIONS ${_urlopts})
add_dependencies(geode_wmg3http geode_socket geode_netutils geode_cookies)
